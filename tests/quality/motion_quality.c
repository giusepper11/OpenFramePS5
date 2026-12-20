#include "motion_quality.h"
#include "motion_view.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

void downsample_motion(const Image *src, Image *half)
{
    half->width = WIDTH / 2;
    half->height = HEIGHT / 2;
    half->time_us = src->time_us;
    for (int y = 0; y < HEIGHT; y += 2)
        for (int x = 0; x < WIDTH; x += 2)
            for (int c = 0; c < CHANNELS; ++c) {
                int sum = src->rgb[y][x][c] + src->rgb[y][x + 1][c] +
                          src->rgb[y + 1][x][c] + src->rgb[y + 1][x + 1][c];
                half->rgb[y / 2][x / 2][c] = (uint8_t)((sum + 2) / 4);
            }
}

/* For a signed displacement d, A and B sample midpoint offsets
 * -floor(d/2) and ceil(d/2). The largest magnitude in the search window
 * determines both margins, with the extra odd pixel on the high side. */
static void clip_axis(int *start, int *end, int extent, int reach)
{
    int limit = extent - (reach + 1) / 2;
    if (*start < reach / 2)
        *start = reach / 2;
    if (*end > limit)
        *end = limit;
}

static unsigned common_support(int width, int height, Shift seed, int radius,
                               int *left, int *right, int *top, int *bottom)
{
    clip_axis(left, right, width, abs(seed.x) + radius);
    clip_axis(top, bottom, height, abs(seed.y) + radius);
    if (*left >= *right || *top >= *bottom)
        return 0;
    return (unsigned)((*right - *left) * (*bottom - *top));
}

unsigned refinement_support(int left, int top, Shift seed)
{
    int right = left + BLOCK, bottom = top + BLOCK;
    return common_support(WIDTH, HEIGHT, seed, 1, &left, &right, &top, &bottom);
}

ConfidenceAction confidence_action(BlockEstimate coarse, BlockEstimate refined,
                                   unsigned support, ConfidencePolicy policy)
{
    if (!support)
        return refined.confidence == STRONG ? MQ_REJECTED : MQ_UNCHANGED;
    if (support < policy.minimum) {
        if (policy.veto && coarse.confidence != STRONG && refined.confidence == STRONG)
            return MQ_REJECTED;
    } else if (policy.inherit && coarse.confidence == STRONG && refined.confidence == WEAK &&
               refined.costs.ties == 1 && coarse.d.x == refined.d.x && coarse.d.y == refined.d.y &&
               block_confidence(refined.costs, (int)support * CHANNELS) == WEAK) {
        return MQ_INHERITED;
    }
    return MQ_UNCHANGED;
}

BlockEstimate search_view(LocalInput a, LocalInput b, int left, int top,
                          Shift seed, int radius, unsigned *positions)
{
    BlockEstimate best = { .costs = { INT_MAX, INT_MAX, 0 }, .confidence = AMBIGUOUS };
    int right = left + BLOCK, bottom = top + BLOCK;
    unsigned support = common_support(a.layout.width, a.layout.height, seed, radius,
                                      &left, &right, &top, &bottom);
    *positions = support;
    if (!support)
        return best;

    for (int dy = seed.y - radius; dy <= seed.y + radius; ++dy) {
        for (int dx = seed.x - radius; dx <= seed.x + radius; ++dx) {
            int u = floor_half(dx), v = floor_half(dy);
            int cost = 0;
            for (int y = top; y < bottom; ++y)
                for (int x = left; x < right; ++x)
                    for (int c = 0; c < CHANNELS; ++c)
                        cost += abs(texel(a, x-u, y-v)[c] -
                                    texel(b, x-u+dx, y-v+dy)[c]);
            if (rank_motion_cost(&best.costs, cost))
                best.d = (Shift){ dx, dy };
        }
    }
    best.confidence = block_confidence(best.costs, (int)support * CHANNELS);
    return best;
}

static BlockEstimate search(const Image *a, const Image *b, int left, int top,
                            Shift seed, int radius)
{
    unsigned support;
    return search_view(fixed_view(a), fixed_view(b), left, top, seed, radius, &support);
}

BlockEstimate refine_motion(const Image *a, const Image *b, int left, int top, Shift seed)
{
    return search(a, b, left, top, seed, 1);
}

Decision reconstruct_view(LocalInput a, LocalInput b, int x, int y,
                          GlobalEstimate global, BlockEstimate block,
                          uint8_t *pixel, unsigned *rescues)
{
    memcpy(pixel, texel(a, x, y), CHANNELS);
    if (!memcmp(pixel, texel(b, x, y), CHANNELS))
        return STATIONARY;

    bool rescue = block.confidence != STRONG;
    if (rescue && !global.reliable)
        return FALLBACK;

    Shift d = rescue ? global.d : block.d;
    uint8_t first[CHANNELS], last[CHANNELS];
    bool have_a = sample_view(a, 2 * x - d.x, 2 * y - d.y, first);
    bool have_b = sample_view(b, 2 * x + d.x, 2 * y + d.y, last);
    if (!have_a && !have_b)
        return FALLBACK;
    if (rescue)
        ++*rescues;
    if (have_a && have_b) {
        for (int c = 0; c < CHANNELS; ++c)
            pixel[c] = (uint8_t)((first[c] + last[c]) / 2);
        return MATCHED;
    }

    int offset = rescue ? global.exposure : 0;
    for (int c = 0; c < CHANNELS; ++c) {
        int twice = have_a ? 2 * first[c] + offset : 2 * last[c] - offset;
        pixel[c] = (uint8_t)(twice < 0 ? 0 : twice > 510 ? 255 : twice / 2);
    }
    return have_a ? A_ONLY : B_ONLY;
}

void reconstruct_motion(const Image *a, const Image *b, GlobalEstimate global,
                        MotionPrediction *out)
{
    out->image.width = WIDTH;
    out->image.height = HEIGHT;
    out->image.time_us = a->time_us + (b->time_us - a->time_us) / 2;
    memset(out->counts, 0, sizeof out->counts);
    out->global_rescues = 0;
    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x) {
            Decision decision = reconstruct_view(fixed_view(a), fixed_view(b), x, y, global,
                out->blocks[y / BLOCK][x / BLOCK], out->image.rgb[y][x], &out->global_rescues);
            out->decisions[y * WIDTH + x] = (uint8_t)decision;
            ++out->counts[decision];
        }
}

static bool compare_fields(const Image *a, const Image *b, MotionPrediction out[MQ_COUNT],
                           ConfidencePolicy policy, ConfidenceReport *report)
{
    of_plan plan;
    if (!a || !b || !out || a->width != WIDTH || b->width != WIDTH ||
        a->height != HEIGHT || b->height != HEIGHT || !plan_pair(a, b, &plan))
        return false;

    MotionPrediction *half = &out[report ? 0 : MQ_HALF];
    MotionPrediction *hierarchical = &out[report ? 1 : MQ_HIERARCHICAL];
    if (report)
        memset(report, 0, sizeof *report);
    Image half_a, half_b;
    downsample_motion(a, &half_a);
    downsample_motion(b, &half_b);
    for (int y = 0; y < BLOCKS_Y; y += 2) {
        for (int x = 0; x < BLOCKS_X; x += 2) {
            BlockEstimate coarse = search(&half_a, &half_b, x * BLOCK / 2, y * BLOCK / 2,
                                          (Shift){ 0, 0 }, MOTION_RADIUS);
            coarse.d.x *= 2;
            coarse.d.y *= 2;
            for (int j = y; j < y + 2; ++j)
                for (int i = x; i < x + 2; ++i) {
                    int left = i * BLOCK, top = j * BLOCK;
                    BlockEstimate refined = refine_motion(a, b, left, top, coarse.d);
                    half->blocks[j][i] = coarse;
                    hierarchical->blocks[j][i] = refined;
                    if (!report) {
                        out[MQ_FULL].blocks[j][i] = estimate_block(a, b, left, top);
                        continue;
                    }

                    unsigned support = refinement_support(left, top, coarse.d);
                    ConfidenceAction action = confidence_action(coarse, refined, support, policy);
                    report->support[j][i] = support;
                    report->actions[j][i] = action;
                    ++report->counts[action];
                    if (action == MQ_REJECTED)
                        refined.confidence = AMBIGUOUS;
                    else if (action == MQ_INHERITED)
                        refined.confidence = STRONG;
                    out[2].blocks[j][i] = refined;
                }
        }
    }
    GlobalEstimate global = estimate_global(a, b, true, NULL);
    for (int m = 0; m < MQ_COUNT; ++m)
        reconstruct_motion(a, b, global, &out[m]);
    return true;
}

bool compare_motion(const Image *a, const Image *b, MotionPrediction out[MQ_COUNT])
{
    return compare_fields(a, b, out, (ConfidencePolicy){0}, NULL);
}

bool compare_confidence(const Image *a, const Image *b, ConfidencePolicy policy,
                        MotionPrediction out[MQ_COUNT], ConfidenceReport *report)
{
    return report && compare_fields(a, b, out, policy, report);
}
