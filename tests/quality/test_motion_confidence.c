#include "motion_quality.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

enum { HALF, ORIGINAL, CORRECTED };
static const ConfidencePolicy candidate = {16, true, true};

static uint64_t sae(const Image *image, const Image *reference, Region area)
{
    Score result;
    CHECK(score(image, reference, area, &result));
    return result.sae;
}

/* Enumerate both endpoint addresses for all nine shifts independently
   of the estimator's analytical clipping bounds. */
static bool valid_axis(int p, int shift, int size)
{
    int a = p - floor_half(shift), b = a + shift;
    return a >= 0 && a < size && b >= 0 && b < size;
}

static void test_support(void)
{
    const Shift seeds[] = {{0,0}, {12,-8}, {-12,8}, {-16,-16}, {16,16}};
    for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; ++i)
        for (int top = 0; top < HEIGHT; top += BLOCK)
            for (int left = 0; left < WIDTH; left += BLOCK) {
                unsigned count = 0;
                for (int y = top; y < top + BLOCK; ++y)
                    for (int x = left; x < left + BLOCK; ++x) {
                        bool valid = true;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                                valid &= valid_axis(x, seeds[i].x + dx, WIDTH) &&
                                         valid_axis(y, seeds[i].y + dy, HEIGHT);
                        count += valid;
                    }
                CHECK(refinement_support(left, top, seeds[i]) == count);
            }
}

static void test_actions(void)
{
    BlockEstimate strong = {{4,0}, {0,1000,1}, STRONG};
    BlockEstimate weak = {{4,0}, {500,1000,1}, WEAK};
    CHECK(confidence_action(weak, strong, 0, candidate) == MQ_REJECTED);
    CHECK(confidence_action(weak, strong, 15, candidate) == MQ_REJECTED);
    CHECK(confidence_action(weak, strong, 16, candidate) == MQ_UNCHANGED);
    CHECK(confidence_action(weak, strong, 17, candidate) == MQ_UNCHANGED);
    CHECK(confidence_action(strong, weak, 15, candidate) == MQ_UNCHANGED);
    CHECK(confidence_action(strong, weak, 16, candidate) == MQ_INHERITED);
    CHECK(confidence_action(strong, weak, 17, candidate) == MQ_INHERITED);
    CHECK(confidence_action(weak, weak, 16, candidate) == MQ_UNCHANGED);
    BlockEstimate other = weak;
    other.costs.ties = 2;
    CHECK(confidence_action(strong, other, 16, candidate) == MQ_UNCHANGED);
    other = weak;
    other.costs.second = other.costs.best + 95; /* gap below 2 per channel */
    CHECK(confidence_action(strong, other, 16, candidate) == MQ_UNCHANGED);
    for (int sign = -1; sign <= 1; sign += 2) {
        other = weak;
        other.d.x += sign;
        CHECK(confidence_action(strong, other, 16, candidate) == MQ_UNCHANGED);
        other = strong;
        other.d = (Shift){sign * 3, -sign};
        CHECK(confidence_action(weak, other, 17, candidate) == MQ_UNCHANGED);
    }
}

static void test_isolation(void)
{
    Image a, b, ref;
    MotionPrediction cold[MQ_COUNT], out[MQ_COUNT];
    ConfidenceReport report, before;
    render(CUT, 4, &a);
    render(CUT, 6, &b);
    render(CUT, 5, &ref);
    CHECK(compare_confidence(&a, &b, candidate, cold, &before));
    CHECK(sae(&cold[CORRECTED].image, &ref, overlay) == 0);
    memset(ref.rgb, 0, sizeof ref.rgb);
    CHECK(sae(&cold[CORRECTED].image, &ref, ring) > 0);

    Image first, last;
    render(SUBPIXEL, 0, &first);
    render(SUBPIXEL, 2, &last);
    CHECK(compare_confidence(&first, &last, candidate, out, &report));
    of_plan plan;
    CHECK(plan_pair(NULL, &a, &plan));
    CHECK(compare_confidence(&a, &b, candidate, out, &report));
    CHECK(!memcmp(report.actions, before.actions, sizeof report.actions));
    for (int m = 0; m < MQ_COUNT; ++m) {
        CHECK(!memcmp(out[m].image.rgb, cold[m].image.rgb, sizeof a.rgb));
        CHECK(!memcmp(out[m].decisions, cold[m].decisions, sizeof out[m].decisions));
        CHECK(out[m].global_rescues == cold[m].global_rescues);
    }

    memset(out, 0xa5, sizeof out);
    memset(&report, 0xa5, sizeof report);
    memcpy(cold, out, sizeof out);
    memcpy(&before, &report, sizeof report);
    --a.width;
    CHECK(!compare_confidence(&a, &b, candidate, out, &report));
    ++a.width;
    for (int dt = -1; dt <= 1; ++dt) {
        b.time_us = a.time_us + dt;
        CHECK(!compare_confidence(&a, &b, candidate, out, &report));
    }
    CHECK(!memcmp(cold, out, sizeof out) && !memcmp(&before, &report, sizeof report));

    b.time_us = a.time_us + 2;
    memset(a.rgb, 0, sizeof a.rgb);
    memset(b.rgb, 255, sizeof b.rgb);
    CHECK(compare_confidence(&a, &b, candidate, out, &report));
    CHECK(out[CORRECTED].counts[FALLBACK] == WIDTH * HEIGHT);
    CHECK(!memcmp(out[CORRECTED].image.rgb, a.rgb, sizeof a.rgb));
}

static void check_failures(Scene scene, int t, const Image *ref,
                           const MotionPrediction out[MQ_COUNT], const ConfidenceReport *report)
{
    const Image *image = &out[CORRECTED].image;
    if ((scene == SUBPIXEL || scene == TRANSPARENCY) && t == 1) {
        CHECK(sae(image, ref, full) <= (scene == SUBPIXEL ? 384u : 26128u));
        for (int x = 0; x < WIDTH; x += WIDTH - BLOCK) {
            Region corner = {x, HEIGHT - BLOCK, x + BLOCK, HEIGHT, REGION_RECTANGLE};
            CHECK(sae(image, ref, corner) <= sae(&out[HALF].image, ref, corner));
            CHECK(report->actions[BLOCKS_Y - 1][x / BLOCK] == MQ_REJECTED);
        }
    }
    if (scene == OCCLUDER && t == 3) {
        Region areas[3];
        occluder_regions(t, areas);
        CHECK(sae(image, ref, areas[2]) <= 5192 && sae(image, ref, full) <= 48858);
        for (int y = 2; y <= 3; ++y) {
            BlockEstimate block = out[CORRECTED].blocks[y][2];
            CHECK(block.d.x == 4 && block.d.y == 0);
            CHECK(report->actions[y][2] == MQ_INHERITED);
        }
    }
}

typedef struct {
    uint64_t half, corrected;
    unsigned regressions;
    bool exact;
} Assessment;

static bool advance(Assessment result)
{
    return result.exact && result.corrected < result.half && result.regressions == 0;
}

static void protect(Assessment *result, uint64_t half, uint64_t corrected)
{
    result->regressions += corrected > half;
}

static void experiment(ConfidencePolicy policy)
{
    Assessment result = { .exact = true };
    uint64_t original = 0, without_repeated = 0;
    unsigned pairs = 0, rejected = 0, inherited = 0;
    for (int s = 0; s < SCENE_COUNT; ++s) {
        Scene scene = (Scene)s;
        for (int t = 1; t < LAST_FRAME; t += 2) {
            if (pair_crosses_cut(scene, t))
                continue;
            Image a, b, ref;
            MotionPrediction out[MQ_COUNT];
            ConfidenceReport report;
            render(scene, t - 1, &a);
            render(scene, t + 1, &b);
            CHECK(compare_confidence(&a, &b, policy, out, &report));
            for (int y = 0; y < BLOCKS_Y; ++y)
                for (int x = 0; x < BLOCKS_X; ++x) {
                    BlockEstimate raw = out[ORIGINAL].blocks[y][x];
                    BlockEstimate selected = out[CORRECTED].blocks[y][x];
                    CHECK(raw.d.x == selected.d.x && raw.d.y == selected.d.y);
                    CHECK(raw.costs.best == selected.costs.best &&
                          raw.costs.second == selected.costs.second &&
                          raw.costs.ties == selected.costs.ties);
                    CHECK(report.support[y][x] == refinement_support(
                        x * BLOCK, y * BLOCK, out[HALF].blocks[y][x].d));
                }
            render(scene, t, &ref);
            const Image *half = &out[HALF].image, *corrected = &out[CORRECTED].image;
            uint64_t error = sae(corrected, &ref, full);
            result.half += sae(half, &ref, full);
            original += sae(&out[ORIGINAL].image, &ref, full);
            result.corrected += error;
            if (scene != REPEATED)
                without_repeated += error;
            ++pairs;
            rejected += report.counts[MQ_REJECTED];
            inherited += report.counts[MQ_INHERITED];
            if (!policy.veto && !policy.inherit)
                CHECK(!memcmp(corrected->rgb, out[ORIGINAL].image.rgb, sizeof ref.rgb));

            if (scene <= DIAGONAL)
                result.exact &= sae(corrected, &ref, scene == STILL ? full : interior) == 0;
            if (scene == HUD || scene == OCCLUDER) {
                Region areas[3] = { full, overlay, ring };
                if (scene == OCCLUDER)
                    occluder_regions(t, areas);
                for (int r = 1; r <= 2; ++r)
                    protect(&result, sae(half, &ref, areas[r]), sae(corrected, &ref, areas[r]));
            }
            if (policy.minimum == candidate.minimum &&
                ((policy.veto && (scene == SUBPIXEL || scene == TRANSPARENCY)) ||
                 (policy.inherit && scene == OCCLUDER)))
                check_failures(scene, t, &ref, out, &report);
        }
    }
    CHECK(pairs == 50 && result.half == 9944404 && original == 9690014);
    CHECK(result.exact);
    CHECK(policy.veto || !rejected);
    CHECK(policy.inherit || !inherited);
    if (policy.veto && policy.inherit && policy.minimum == candidate.minimum) {
        CHECK(advance(result));
        CHECK(result.corrected == 9608226 && without_repeated == 2557986);
        CHECK(rejected == 13 && inherited == 11);
    }
    printf("Synthetic 50 pairs: veto=%d inherit=%d minimum=%u SAE=%" PRIu64
           " excluding repeated=%" PRIu64 " rejected=%u inherited=%u protected losses=%u regional gate=%s\n",
           policy.veto, policy.inherit, policy.minimum, result.corrected, without_repeated,
           rejected, inherited, result.regressions, advance(result) ? "pass" : "hold");
}

static void test_extra_pairs(void)
{
    const Region center = {8, 8, WIDTH - 8, HEIGHT - 8, REGION_RECTANGLE};
    for (int i = 0; i < 3; ++i) {
        Image a, b, ref;
        MotionPrediction out[MQ_COUNT];
        ConfidenceReport report;
        Scene scene = i == 2 ? OCCLUDER : HORIZONTAL;
        int t = i == 2 ? 1 : 3;
        render(scene, i ? 2*t : 0, &a);
        render(scene, i ? 0 : 2*t, &b);
        render(scene, t, &ref);
        a.time_us = 0;
        b.time_us = 2 * ref.time_us;
        CHECK(compare_confidence(&a, &b, candidate, out, &report));
        if (scene == HORIZONTAL) {
            CHECK(out[CORRECTED].blocks[2][2].d.x == (i ? -12 : 12));
            CHECK(sae(&out[CORRECTED].image, &ref, center) == 0);
        } else {
            CHECK(sae(&out[HALF].image, &ref, full) == 74816);
            CHECK(sae(&out[ORIGINAL].image, &ref, full) == 60248);
            printf("Synthetic reversed occlusion corrected SAE=%" PRIu64 "\n",
                   sae(&out[CORRECTED].image, &ref, full));
        }
    }
}

int main(void)
{
    test_support();
    test_actions();
    test_isolation();
    test_extra_pairs();
    Assessment injected = {100, 90, 0, true};
    CHECK(advance(injected));
    protect(&injected, 1, 2);
    CHECK(!advance(injected));
    experiment((ConfidencePolicy){16, false, false});
    experiment((ConfidencePolicy){16, true, false});
    experiment((ConfidencePolicy){16, false, true});
    experiment(candidate);
    experiment((ConfidencePolicy){8, true, true});
    experiment((ConfidencePolicy){32, true, true});
    return EXIT_SUCCESS;
}
