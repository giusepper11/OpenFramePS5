#include "hybrid.h"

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

static uint64_t error(const Image *image, const Image *ref)
{
    Score score_result;
    CHECK(score(image, ref, full, &score_result));
    return score_result.sae;
}

static void test_global_estimate(void)
{
    Image a, b;
    GlobalCandidate candidates[MOTION_CANDIDATES];
    const int zero = MOTION_CANDIDATES / 2;
    render(STILL, 0, &a);
    render(STILL, 2, &b);
    memset(a.rgb, 128, sizeof(a.rgb));
    for (int y = 0; y < HEIGHT; ++y)
        memset(b.rgb[y], y < HEIGHT / 2 ? 120 : 136, sizeof(b.rgb[y]));
    estimate_global(&a, &b, true, candidates);
    CHECK(candidates[zero].exposure == -8 && candidates[zero].cost == 8 * GLOBAL_SAMPLES);

    memset(b.rgb, 120, sizeof(b.rgb));
    GlobalEstimate tie = estimate_global(&a, &b, true, candidates);
    CHECK(tie.d.x == -8 && tie.d.y == -8 && tie.exposure == -8 && !tie.reliable);
    CHECK(tie.costs.best == 0 && tie.costs.second == 0 && tie.costs.ties == MOTION_CANDIDATES);
    CHECK(estimate_global(&b, &a, true, NULL).exposure == 8);

    render(LOW_CONTRAST, 0, &a);
    render(LOW_CONTRAST, 2, &b);
    GlobalEstimate unique = estimate_global(&a, &b, true, NULL);
    CHECK(unique.costs.best == 0 && unique.costs.ties == 1 && unique.reliable);
    CHECK(unique.costs.second > 0 && unique.costs.second < 2 * GLOBAL_SAMPLES);
}

static void test_recovery(int t)
{
    Image a, b, out, ref, control;
    MotionHistory history = { 0 };
    HybridMaps maps;
    render(SUBPIXEL, t - 1, &a);
    render(SUBPIXEL, t + 1, &b);
    render(SUBPIXEL, t, &ref);
    CHECK(predict_hybrid(&a, &b, &control, &maps, &history, COMPENSATE));
    CHECK(predict_hybrid(&a, &b, &out, &maps, &history, RECOVER_BORDER));
    CHECK(error(&out, &ref) < error(&control, &ref));
    CHECK(maps.exposure == 0);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int i = y * WIDTH + x;
            bool left = x >= 2 && y < HEIGHT - 1;
            bool right = x < WIDTH - 2 && y >= 1;
            int source = left == right ? KEPT : left ? BORDER_A : BORDER_B;
            int decision = left ? (right ? RESAMPLED : A_ONLY) : (right ? B_ONLY : FALLBACK);
            CHECK(maps.source[i] == source && maps.decisions[i] == decision);
            const Image *expected = left || right ? &ref : &a;
            CHECK(memcmp(out.rgb[y][x], expected->rgb[y][x], CHANNELS) == 0);
        }
    }

    render(LIGHTING, t - 1, &a);
    render(LIGHTING, t + 1, &b);
    render(LIGHTING, t, &ref);
    CHECK(predict_hybrid(&a, &b, &control, &maps, &history, SELECT_MOTION));
    CHECK(predict_hybrid(&a, &b, &out, &maps, &history, COMPENSATE));
    CHECK(maps.exposure == 24 && error(&out, &ref) < error(&control, &ref));
    CHECK(predict_hybrid(&a, &b, &out, &maps, &history, USE_HISTORY));
    predict(MOTION, &a, &b, &control);
    CHECK(error(&out, &ref) < error(&control, &ref));
    Workspace work;
    CHECK(predict_robust(&a, &b, &control, maps.decisions, maps.confidence, &work));
    CHECK(error(&out, &ref) < error(&control, &ref));
}

static void test_visibility(int t)
{
    Image a, b, ref, old, out;
    HybridMaps maps;
    MotionHistory history = { 0 };
    render(CROSSING, t - 1, &a);
    render(CROSSING, t + 1, &b);
    render(CROSSING, t, &ref);
    CHECK(predict_hybrid(&a, &b, &old, &maps, &history, RECOVER_BORDER));
    CHECK(predict_hybrid(&a, &b, &out, &maps, &history, REVALIDATE));
    CHECK(error(&out, &ref) < error(&old, &ref));
    CHECK(memchr(maps.source, RECHECKED, sizeof(maps.source)));
    render(OCCLUDER, t - 1, &a);
    render(OCCLUDER, t + 1, &b);
    render(OCCLUDER, t, &ref);
    CHECK(predict_hybrid(&a, &b, &out, &maps, &history, USE_HISTORY));
    CHECK(!error(&out, &ref));
}

static void test_history(void)
{
    Image a, b, ref, cold, warm;
    MotionHistory history = { 0 }, reset = { 0 };
    HybridMaps maps;
    render(CUE_LOSS, 0, &a);
    render(CUE_LOSS, 2, &b);
    CHECK(predict_hybrid(&a, &b, &warm, &maps, &history, USE_HISTORY));
    CHECK(history.valid && history.d.x == 6 && history.d.y == 0);
    render(CUE_LOSS, 1, &ref);
    CHECK(error(&warm, &ref) < error(&a, &ref));
    a = b;
    render(CUE_LOSS, 4, &b);
    render(CUE_LOSS, 3, &ref);
    CHECK(predict_hybrid(&a, &b, &cold, &maps, &reset, USE_HISTORY));
    CHECK(!memchr(maps.source, TEMPORAL, sizeof(maps.source)));
    for (int i = 0; i < 2; ++i) {
        MotionHistory stale = history;
        if (i)
            stale.interval_us += 10;
        else
            stale.end_us--;
        CHECK(predict_hybrid(&a, &b, &warm, &maps, &stale, USE_HISTORY));
        CHECK(!memcmp(cold.rgb, warm.rgb, sizeof(cold.rgb)));
    }
    CHECK(predict_hybrid(&a, &b, &warm, &maps, &history, USE_HISTORY));
    CHECK(memchr(maps.source, TEMPORAL, sizeof(maps.source)));
    CHECK(!history.valid && error(&warm, &ref) < error(&cold, &ref));
    a = b;
    render(CUE_LOSS, 6, &b);
    CHECK(predict_hybrid(&a, &b, &warm, &maps, &history, USE_HISTORY));
    CHECK(!memchr(maps.source, TEMPORAL, sizeof(maps.source)));

    history = (MotionHistory){ 0 };
    for (int t = 1; t < LAST_FRAME; t += 2) {
        render(REPEATED, t - 1, &a);
        render(REPEATED, t + 1, &b);
        render(REPEATED, t, &ref);
        CHECK(predict_hybrid(&a, &b, &warm, &maps, &history, USE_HISTORY));
        CHECK(!history.valid && !memchr(maps.source, TEMPORAL, sizeof(maps.source)));
        CHECK(error(&warm, &ref) == WIDTH * HEIGHT * CHANNELS * 255);
    }
}

static void test_invalid(void)
{
    Image a, b, out, saved;
    HybridMaps maps, before;
    MotionHistory history = { .valid = true };
    render(STILL, 0, &a);
    render(STILL, 2, &b);
    memset(&out, 42, sizeof(out));
    memset(&maps, 42, sizeof(maps));
    memcpy(&saved, &out, sizeof(out));
    memcpy(&before, &maps, sizeof(maps));
    b.height--;
    CHECK(!predict_hybrid(&a, &b, &out, &maps, &history, USE_HISTORY));
    b.height++;
    b.time_us = a.time_us + 1;
    CHECK(!predict_hybrid(&a, &b, &out, &maps, &history, USE_HISTORY));
    CHECK(history.valid && !memcmp(&out, &saved, sizeof(out)));
    CHECK(!memcmp(&maps, &before, sizeof(maps)));
}

/* Keep stage comparisons reproducible without extending the stable CSV. */
static void compare_stages(void)
{
    Image a, b, ref, out, robust;
    HybridMaps maps;
    Workspace work;
    uint64_t stress[USE_HISTORY + 1] = { 0 }, cue[USE_HISTORY + 1] = { 0 };
    uint64_t baseline = 0, global = 0;
    for (int s = STILL; s < SCENE_COUNT; ++s) {
        MotionHistory history = { 0 };
        for (int t = 1; t < LAST_FRAME; t += 2) {
            if (s == CUT && t == 3) {
                history = (MotionHistory){ 0 };
                continue;
            }
            render((Scene)s, t - 1, &a);
            render((Scene)s, t + 1, &b);
            render((Scene)s, t, &ref);
            CHECK(predict_robust(&a, &b, &robust, maps.decisions, maps.confidence, &work));
            if (s >= SUBPIXEL && s <= PARALLAX) {
                baseline += error(&robust, &ref);
                predict(MOTION, &a, &b, &out);
                global += error(&out, &ref);
            }
            for (int stage = SELECT_MOTION; stage <= USE_HISTORY; ++stage) {
                MotionHistory cold = { 0 };
                CHECK(predict_hybrid(&a, &b, &out, &maps,
                                     stage == USE_HISTORY ? &history : &cold, (Stage)stage));
                if (s == CUE_LOSS)
                    cue[stage] += error(&out, &ref);
                else if (s >= SUBPIXEL)
                    stress[stage] += error(&out, &ref);
                else
                    CHECK(!memcmp(robust.rgb, out.rgb, sizeof(out.rgb)));
            }
        }
    }
    CHECK(stress[USE_HISTORY] < baseline && stress[USE_HISTORY] < global);
    CHECK(cue[USE_HISTORY] < cue[REVALIDATE]);
    const char *names[] = { "selection", "exposure", "border", "visibility", "history" };
    puts("synthetic-host stage,stress_sae,cue_loss_sae");
    for (int i = SELECT_MOTION; i <= USE_HISTORY; ++i)
        printf("%s,%" PRIu64 ",%" PRIu64 "\n", names[i], stress[i], cue[i]);
}

int main(void)
{
    test_global_estimate();
    test_invalid();
    test_history();
    compare_stages();
    for (int t = 1; t < LAST_FRAME; t += 2) {
        test_recovery(t);
        test_visibility(t);
    }
    return 0;
}
