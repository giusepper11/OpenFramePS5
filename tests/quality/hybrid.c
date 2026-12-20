#include "motion_view.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* The lower median minimizes absolute residual for a shared additive offset.
 * All 289 shifts use the same interior midpoint grid. */
static GlobalCandidate measure(LocalInput a, LocalInput b, int dx, int dy, bool compensate, int samples)
{
    int histogram[511] = { 0 };
    int x0 = MARGIN - floor_half(dx);
    int y0 = MARGIN - floor_half(dy);
    for (int y = y0; y < y0 + a.layout.height - 2 * MARGIN; ++y)
        for (int x = x0; x < x0 + a.layout.width - 2 * MARGIN; ++x)
            for (int c = 0; c < CHANNELS; ++c)
                ++histogram[255 + texel(b, x+dx, y+dy)[c] - texel(a, x, y)[c]];

    return global_histogram(histogram,compensate,samples);
}

GlobalCandidate global_histogram(const int histogram[511], bool compensate, int samples)
{
    int center = 255;
    if (compensate) {
        int count = 0;
        center = 0;
        while ((count += histogram[center]) < (samples + 1) / 2)
            ++center;
    }
    int cost = 0;
    for (int i = 0; i <= 510; ++i)
        cost += histogram[i] * abs(i - center);
    return (GlobalCandidate){ center - 255, cost };
}

GlobalCandidate global_trial(LocalInput a, LocalInput b, Shift d)
{
    int n = (a.layout.width-2*MARGIN)*(a.layout.height-2*MARGIN);
    return measure(a,b,d.x,d.y,true,n*CHANNELS);
}

GlobalEstimate global_view(LocalInput a, LocalInput b, bool compensate,
                               GlobalCandidate *candidates)
{
    GlobalEstimate result = { .costs = { INT_MAX, INT_MAX, 0 } };
    int samples = (a.layout.width - 2 * MARGIN) * (a.layout.height - 2 * MARGIN) * CHANNELS;
    int index = 0;
    for (int dy = -MOTION_RADIUS; dy <= MOTION_RADIUS; ++dy) {
        for (int dx = -MOTION_RADIUS; dx <= MOTION_RADIUS; ++dx, ++index) {
            GlobalCandidate trial = measure(a, b, dx, dy, compensate, samples);
            if (candidates)
                candidates[index] = trial;
            if (rank_motion_cost(&result.costs, trial.cost)) {
                result.d = (Shift){ dx, dy };
                result.exposure = trial.exposure;
            }
        }
    }
    /* A unique exact match also admits small gaps on low-contrast images. */
    MotionCosts costs = result.costs;
    result.reliable = costs.best <= 9 * samples &&
                      (costs.second - costs.best >= 2 * samples || (costs.best == 0 && costs.second > 0));
    return result;
}

GlobalEstimate estimate_global(const Image *a, const Image *b, bool compensate,
                               GlobalCandidate candidates[MOTION_CANDIDATES])
{
    return global_view(fixed_view(a), fixed_view(b), compensate, candidates);
}

static void reconstruct(const Image *a, const Image *b, Image *out, HybridMaps *maps,
                        int x, int y, GlobalEstimate motion, Stage stage)
{
    int i = y * WIDTH + x;
    /* Periodic detail can look stationary inside a block even when a
     * distinct feature elsewhere identifies a unique exact translation. */
    bool periodic = maps->decisions[i] == STATIONARY && maps->confidence[i] == AMBIGUOUS &&
                    !motion.costs.best && !motion.exposure && (motion.d.x || motion.d.y);
    if (!periodic && maps->decisions[i] != FALLBACK && maps->decisions[i] != BLENDED)
        return;

    uint8_t first[CHANNELS], last[CHANNELS];
    Shift d = motion.d;
    bool have_a = sample_half(a, 2 * x - d.x, 2 * y - d.y, first);
    bool have_b = sample_half(b, 2 * x + d.x, 2 * y + d.y, last);
    uint8_t *pixel = out->rgb[y][x];
    if (have_a && have_b) {
        /* A strong local block may reject a pixel on a layer boundary.
         * Require independent agreement before overriding that rejection. */
        int residual = 0;
        for (int c = 0; c < CHANNELS; ++c)
            residual += abs(last[c] - first[c] - motion.exposure);
        if ((periodic && residual) || (maps->confidence[i] == STRONG && residual > 12 * CHANNELS))
            return;
        for (int c = 0; c < CHANNELS; ++c)
            pixel[c] = (uint8_t)((first[c] + last[c]) / 2);
        maps->decisions[i] = RESAMPLED;
        maps->source[i] = GLOBAL_PAIR;
    } else if (!periodic && stage >= RECOVER_BORDER && (have_a || have_b)) {
        for (int c = 0; c < CHANNELS; ++c) {
            int twice = have_a ? 2 * first[c] + motion.exposure : 2 * last[c] - motion.exposure;
            pixel[c] = (uint8_t)(twice < 0 ? 0 : twice > 510 ? 255 : twice / 2);
        }
        maps->decisions[i] = have_a ? A_ONLY : B_ONLY;
        maps->source[i] = have_a ? BORDER_A : BORDER_B;
    }
}

/* An exact center and at least half of its neighbors must travel together.
 * Search in both directions independently of the earlier visibility pass. */
static bool moving_patch(const Image *from, const Image *to, int x, int y)
{
    for (int dy = -MOTION_RADIUS; dy <= MOTION_RADIUS; ++dy) {
        for (int dx = -MOTION_RADIUS; dx <= MOTION_RADIUS; ++dx) {
            int u = x + dx, v = y + dy;
            if ((!dx && !dy) || u < 1 || u >= WIDTH - 1 || v < 1 || v >= HEIGHT - 1 ||
                memcmp(from->rgb[y][x], to->rgb[v][u], CHANNELS))
                continue;
            int matches = 0;
            for (int j = -1; j <= 1; ++j)
                for (int k = -1; k <= 1; ++k)
                    matches += !memcmp(from->rgb[y + j][x + k], to->rgb[v + j][u + k], CHANNELS);
            if (matches >= 5)
                return true;
        }
    }
    return false;
}

static void revalidate(const Image *a, const Image *b, Image *out, HybridMaps *maps)
{
    int stationary = 0;
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        stationary += maps->decisions[i] == STATIONARY;
    if (stationary <= WIDTH * HEIGHT / 2)
        return;
    for (int y = 1; y < HEIGHT - 1; ++y) {
        for (int x = 1; x < WIDTH - 1; ++x) {
            int i = y * WIDTH + x;
            if (maps->source[i] != KEPT ||
                (maps->decisions[i] != A_ONLY && maps->decisions[i] != B_ONLY))
                continue;
            bool moving_a = moving_patch(a, b, x, y);
            bool moving_b = moving_patch(b, a, x, y);
            if (moving_a == moving_b)
                continue;
            memcpy(out->rgb[y][x], moving_a ? b->rgb[y][x] : a->rgb[y][x], CHANNELS);
            maps->decisions[i] = moving_a ? B_ONLY : A_ONLY;
            maps->source[i] = RECHECKED;
        }
    }
}

static void resolve_tie(const Image *a, const Image *b, Image *out, HybridMaps *maps,
                        MotionHistory prior)
{
    Shift d = prior.d;
    uint64_t interval = b->time_us - a->time_us;
    uint64_t gap = interval > prior.interval_us ? interval - prior.interval_us :
                                                 prior.interval_us - interval;
    if (!prior.valid || prior.end_us != a->time_us || gap > 1 ||
        (!d.x && !d.y) || d.x < -MOTION_RADIUS || d.x > MOTION_RADIUS ||
        d.y < -MOTION_RADIUS || d.y > MOTION_RADIUS)
        return;
    /* An exact raw fit also ties the best compensated cost of zero. */
    if (measure(fixed_view(a), fixed_view(b), d.x, d.y, false, GLOBAL_SAMPLES).cost != 0)
        return;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int i = y * WIDTH + x;
            uint8_t p[CHANNELS], q[CHANNELS];
            if (maps->confidence[i] != AMBIGUOUS || maps->decisions[i] != STATIONARY ||
                !sample_half(a, 2 * x - d.x, 2 * y - d.y, p) ||
                !sample_half(b, 2 * x + d.x, 2 * y + d.y, q) || memcmp(p, q, CHANNELS))
                continue;
            memcpy(out->rgb[y][x], p, CHANNELS);
            maps->decisions[i] = RESAMPLED;
            maps->source[i] = TEMPORAL;
        }
    }
}

bool predict_hybrid(const Image *a, const Image *b, Image *out, HybridMaps *maps,
                    MotionHistory *history, Stage stage)
{
    Workspace work;
    if (!history || !maps || stage < SELECT_MOTION || stage > USE_HISTORY ||
        !predict_robust(a, b, out, maps->decisions, maps->confidence, &work))
        return false;

    GlobalEstimate s = estimate_global(a, b, stage >= COMPENSATE, NULL);
    memset(maps->source, KEPT, sizeof(maps->source));
    maps->exposure = s.exposure;
    if (s.reliable) {
        for (int y = 0; y < HEIGHT; ++y)
            for (int x = 0; x < WIDTH; ++x)
                reconstruct(a, b, out, maps, x, y, s, stage);
    }
    if (stage >= REVALIDATE && !s.d.x && !s.d.y && s.costs.second > s.costs.best)
        revalidate(a, b, out, maps);
    if (stage == USE_HISTORY && s.costs.second == 0)
        resolve_tie(a, b, out, maps, *history);
    *history = (MotionHistory){ s.d, b->time_us, b->time_us - a->time_us,
                               stage == USE_HISTORY && s.reliable };
    return true;
}
