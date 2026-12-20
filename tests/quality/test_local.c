#include "local.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

typedef struct {
    Image prediction;
    uint8_t decisions[WIDTH * HEIGHT];
    Workspace work;
} Run;

static void evaluate(const Image *a, const Image *b, Run *run)
{
    CHECK(predict_local(a, b, &run->prediction, run->decisions, &run->work));
    CHECK(run->prediction.time_us == a->time_us + (b->time_us - a->time_us) / 2);
}

static uint64_t error_sum(const Image *image, const Image *ref, Region region)
{
    Score result;
    CHECK(score(image, ref, region, &result));
    return result.sae;
}

static void test_search(void)
{
    Image a, b;
    Run run;
    render(SPLIT, 0, &a);
    render(SPLIT, 2, &b);
    evaluate(&a, &b, &run);
    for (int y = 0; y < BLOCKS_Y; ++y) {
        for (int x = 0; x < BLOCKS_X; ++x) {
            BlockMotion block = run.work.blocks[y][x];
            CHECK(block.supported && block.d.y == 0);
            CHECK(block.d.x == (y < 3 ? 2 : -2));
        }
    }

    /* A corner contributes 4x4 samples and an interior block contributes 8x8.
     * Only shift zero can match both the unique x and y channels. */
    render(STILL, 2, &b);
    for (int y = 4; y < 6; ++y)
        for (int x = 4; x < 8; ++x)
            b.rgb[y][x][2] ^= 1;
    for (int y = 8; y < 12; ++y)
        for (int x = 8; x < 16; ++x)
            b.rgb[y][x][2] ^= 1;
    evaluate(&a, &b, &run);
    CHECK(run.work.blocks[0][0].supported && run.work.blocks[1][1].supported);
    b.rgb[6][4][2] ^= 1;
    b.rgb[12][8][2] ^= 1;
    evaluate(&a, &b, &run);
    CHECK(!run.work.blocks[0][0].supported && !run.work.blocks[1][1].supported);

    /* Period four makes half-shifts of -1 and +1 equally good. */
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            memset(a.rgb[y][x], x % 4, CHANNELS);
            memset(b.rgb[y][x], (x + 2) % 4, CHANNELS);
        }
    }
    evaluate(&a, &b, &run);
    CHECK(run.work.blocks[1][1].d.x == -1 && run.work.blocks[1][1].d.y == 0);
}

static void test_decisions(void)
{
    Image a, b;
    Run run;
    render(HORIZONTAL, 0, &a);
    render(HORIZONTAL, 2, &b);
    const uint8_t marker[] = { 7, 11, 19 };
    for (int y = 9; y < 12; ++y) {
        memcpy(a.rgb[y][15], marker, CHANNELS);
        memcpy(b.rgb[y][15], marker, CHANNELS);
    }
    evaluate(&a, &b, &run);
    for (int y = 9; y < 12; ++y) {
        CHECK(run.decisions[y * WIDTH + 15] == STATIONARY);
        CHECK(memcmp(run.prediction.rgb[y][15], marker, CHANNELS) == 0);
        CHECK(run.decisions[y * WIDTH + 13] == A_ONLY);
        CHECK(run.decisions[y * WIDTH + 17] == B_ONLY);
    }
    CHECK(run.decisions[0] == B_ONLY && run.decisions[63] == A_ONLY);
    CHECK(run.decisions[32] == MATCHED);
    CHECK(memcmp(run.prediction.rgb[0][0], b.rgb[0][2], CHANNELS) == 0);
    CHECK(memcmp(run.prediction.rgb[0][63], a.rgb[0][61], CHANNELS) == 0);
    CHECK(memcmp(run.prediction.rgb[0][32], a.rgb[0][30], CHANNELS) == 0);

    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    evaluate(&a, &b, &run);
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        CHECK(run.decisions[i] == FALLBACK);
    CHECK(memcmp(run.prediction.rgb, a.rgb, sizeof(a.rgb)) == 0);
}

static void test_controls(void)
{
    Image a, b, ref, global;
    Run run;
    const Scene scenes[] = { STILL, HORIZONTAL, VERTICAL, DIAGONAL, HUD, SPLIT, OCCLUDER };
    for (size_t s = 0; s < sizeof(scenes) / sizeof(scenes[0]); ++s) {
        Scene scene = scenes[s];
        for (int t = 1; t < LAST_FRAME; t += 2) {
            render(scene, t - 1, &a);
            render(scene, t + 1, &b);
            const Image saved_a = a, saved_b = b;
            evaluate(&a, &b, &run);
            CHECK(memcmp(a.rgb, saved_a.rgb, sizeof(a.rgb)) == 0);
            CHECK(memcmp(b.rgb, saved_b.rgb, sizeof(b.rgb)) == 0);
            render(scene, t, &ref);
            predict(MOTION, &a, &b, &global);
            const Image *p = &run.prediction;
            if (scene == HUD) {
                CHECK(error_sum(p, &ref, overlay) == 0);
                CHECK(error_sum(p, &ref, ring) < error_sum(&global, &ref, ring));
                CHECK(error_sum(p, &ref, full) < error_sum(&global, &ref, full));
            } else if (scene == SPLIT) {
                CHECK(error_sum(p, &ref, upper) == 0 && error_sum(p, &ref, lower) == 0);
                CHECK(error_sum(&global, &ref, interior) > 0);
            } else if (scene == OCCLUDER) {
                Region regions[3];
                occluder_regions(t, regions);
                CHECK(error_sum(p, &ref, regions[0]) == 0);
                CHECK(error_sum(p, &ref, regions[1]) + error_sum(p, &ref, regions[2]) ==
                      error_sum(p, &ref, full));
                /* Protocol 2 cannot tell which moving surface hid the other.
                 * Keep this measured failure visible in the decision map. */
                for (int y = 0; y < HEIGHT; ++y) {
                    for (int x = 0; x < WIDTH; ++x) {
                        int u = x - (12 + 2 * t);
                        bool partial = y >= 16 && y < 32 &&
                            ((u >= -4 && u < 0) || (u >= 16 && u < 20));
                        CHECK((run.decisions[y * WIDTH + x] == FALLBACK) == partial);
                    }
                }
            } else {
                CHECK(error_sum(p, &ref, scene == STILL ? full : interior) == 0);
            }
        }
    }
}

static void test_isolation_and_limits(void)
{
    Image a, b, ref;
    Run first, second;
    render(HUD, 2, &a);
    render(HUD, 4, &b);
    render(HUD, 3, &ref);
    evaluate(&a, &b, &first);
    CHECK(error_sum(&first.prediction, &ref, overlay) == 0);
    ref.rgb[16][29][0] ^= 1;
    CHECK(error_sum(&first.prediction, &ref, ring) == 1);

    /* A five-pixel half-shift lies outside the four-pixel search. */
    Image start, end;
    render(HORIZONTAL, 0, &start);
    render(HORIZONTAL, 5, &end);
    end.time_us = 33333;
    evaluate(&start, &end, &second);
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        CHECK(second.decisions[i] == FALLBACK);
    CHECK(memcmp(second.prediction.rgb, start.rgb, sizeof(start.rgb)) == 0);

    evaluate(&a, &b, &second);
    CHECK(memcmp(first.prediction.rgb, second.prediction.rgb, sizeof(a.rgb)) == 0);
    CHECK(memcmp(first.decisions, second.decisions, sizeof(first.decisions)) == 0);

    /* Alternating columns move one pixel per step. Both real inputs agree
     * everywhere, yet every withheld channel is the opposite value. */
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            memset(a.rgb[y][x], (x % 2) * 255, CHANNELS);
            memset(b.rgb[y][x], (x % 2) * 255, CHANNELS);
            memset(ref.rgb[y][x], (1 - x % 2) * 255, CHANNELS);
        }
    }
    evaluate(&a, &b, &second);
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        CHECK(second.decisions[i] == STATIONARY);
    CHECK(error_sum(&second.prediction, &ref, full) == 9216u * 255);
}

int main(void)
{
    test_search();
    test_decisions();
    test_controls();
    test_isolation_and_limits();
    return EXIT_SUCCESS;
}
