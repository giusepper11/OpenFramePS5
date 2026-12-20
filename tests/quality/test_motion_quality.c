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

static void check_block(BlockEstimate got, BlockEstimate expected)
{
    CHECK(got.d.x == expected.d.x && got.d.y == expected.d.y);
    CHECK(got.costs.best == expected.costs.best && got.costs.second == expected.costs.second);
    CHECK(got.costs.ties == expected.costs.ties && got.confidence == expected.confidence);
}

static void test_fields(void)
{
    Image a, b, half;
    MotionPrediction out[MQ_COUNT];
    render(NOISE, 0, &a);
    render(NOISE, 2, &b);
    downsample_motion(&a, &half);
    CHECK(half.width == 32 && half.height == 24);
    for (int y = 0; y < HEIGHT; y += 2)
        for (int x = 0; x < WIDTH; x += 2)
            for (int c = 0; c < CHANNELS; ++c) {
                int sum = a.rgb[y][x][c] + a.rgb[y][x+1][c] +
                          a.rgb[y+1][x][c] + a.rgb[y+1][x+1][c];
                CHECK(half.rgb[y/2][x/2][c] == (sum + 2) / 4);
            }

    CHECK(compare_motion(&a, &b, out));
    for (int y = 0; y < BLOCKS_Y; ++y)
        for (int x = 0; x < BLOCKS_X; ++x) {
            BlockEstimate seed = out[MQ_HALF].blocks[y][x];
            CHECK(seed.d.x % 2 == 0 && seed.d.y % 2 == 0);
            check_block(seed, out[MQ_HALF].blocks[y - y%2][x - x%2]);
            check_block(out[MQ_FULL].blocks[y][x], estimate_block(&a, &b, x*BLOCK, y*BLOCK));
            check_block(out[MQ_HIERARCHICAL].blocks[y][x],
                        refine_motion(&a, &b, x*BLOCK, y*BLOCK, seed.d));
        }

    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    CHECK(compare_motion(&a, &b, out));
    BlockEstimate coarse = out[MQ_HALF].blocks[1][1];
    CHECK(coarse.d.x == -16 && coarse.d.y == -16 && coarse.costs.ties == 289);
    CHECK(coarse.confidence == AMBIGUOUS);
    BlockEstimate tied = refine_motion(&a, &b, 16, 16, (Shift){2,-2});
    CHECK(tied.d.x == 1 && tied.d.y == -3 && tied.costs.ties == 9);
    CHECK(tied.confidence == AMBIGUOUS);
    BlockEstimate empty = refine_motion(&a, &b, 0, 0, (Shift){16,16});
    CHECK(empty.costs.ties == 0 && empty.confidence == AMBIGUOUS);
    for (int m = 0; m < MQ_COUNT; ++m) {
        CHECK(out[m].counts[FALLBACK] == WIDTH * HEIGHT && !out[m].global_rescues);
        CHECK(!memcmp(out[m].image.rgb, a.rgb, sizeof(a.rgb)));
    }

    render(SUBPIXEL, 0, &a);
    render(SUBPIXEL, 2, &b);
    BlockEstimate forward = refine_motion(&a, &b, 0, 0, (Shift){2,-2});
    BlockEstimate reverse = refine_motion(&b, &a, WIDTH-BLOCK, HEIGHT-BLOCK, (Shift){-2,2});
    CHECK(forward.d.x == 3 && forward.d.y == -1 && forward.costs.ties == 1);
    CHECK(reverse.d.x == -3 && reverse.d.y == 1 && reverse.costs.ties == 1);
    CHECK(forward.costs.best == 0 && reverse.costs.best == 0);
}

static void test_reconstruction(void)
{
    Image a, b, ref;
    MotionPrediction out[MQ_COUNT];
    for (int s = STILL; s <= DIAGONAL; ++s)
        for (int t = 1; t < LAST_FRAME; t += 2) {
            render((Scene)s, t-1, &a);
            render((Scene)s, t+1, &b);
            render((Scene)s, t, &ref);
            CHECK(compare_motion(&a, &b, out));
            for (int m = 0; m < MQ_COUNT; ++m) {
                Score result;
                CHECK(score(&out[m].image, &ref, s == STILL ? full : interior, &result));
                CHECK(result.sae == 0);
                CHECK(out[m].image.time_us == a.time_us + (b.time_us - a.time_us) / 2);
                unsigned counts[DECISION_COUNT] = {0};
                for (int p = 0; p < WIDTH * HEIGHT; ++p) {
                    CHECK(out[m].decisions[p] < DECISION_COUNT);
                    ++counts[out[m].decisions[p]];
                }
                for (int i = 0; i < DECISION_COUNT; ++i)
                    CHECK(counts[i] == out[m].counts[i]);
            }
        }

    /* Shift (2,2) leaves two unsupported corners. Exercise signed
       half-exposure corrections on opposite borders independently. */
    memset(a.rgb, 20, sizeof(a.rgb));
    memset(b.rgb, 25, sizeof(b.rgb));
    MotionPrediction forced = {0};
    for (int y = 0; y < BLOCKS_Y; ++y)
        for (int x = 0; x < BLOCKS_X; ++x)
            forced.blocks[y][x].confidence = WEAK;
    GlobalEstimate global = { .d = {2,2}, .exposure = 5, .reliable = true };
    reconstruct_motion(&a, &b, global, &forced);
    CHECK(forced.counts[FALLBACK] == 2 && forced.global_rescues == WIDTH * HEIGHT - 2);
    CHECK(forced.counts[MATCHED] == (WIDTH - 2) * (HEIGHT - 2));
    CHECK(forced.decisions[WIDTH-1] == FALLBACK && forced.image.rgb[0][WIDTH-1][0] == 20);
    CHECK(forced.decisions[0] == B_ONLY && forced.image.rgb[0][0][0] == 22);
    CHECK(forced.decisions[WIDTH*HEIGHT-1] == A_ONLY);
    CHECK(forced.image.rgb[HEIGHT-1][WIDTH-1][0] == 22);
}

static void test_isolation(void)
{
    Image a, b, ref, other_a, other_b;
    MotionPrediction first[MQ_COUNT], out[MQ_COUNT];
    render(CUT, 4, &a);
    render(CUT, 6, &b);
    render(CUT, 5, &ref);
    CHECK(compare_motion(&a, &b, first));
    Score before, after;
    CHECK(score(&first[MQ_FULL].image, &ref, overlay, &before));
    render(CUT, 0, &other_a);
    render(CUT, 2, &other_b);
    CHECK(compare_motion(&other_a, &other_b, out));
    of_plan plan;
    CHECK(pair_crosses_cut(CUT, 3) && plan_pair(NULL, &a, &plan));
    memset(ref.rgb, 0, sizeof(ref.rgb));
    CHECK(score(&first[MQ_FULL].image, &ref, ring, &after));
    CHECK(before.samples != after.samples && before.sae != after.sae);
    CHECK(compare_motion(&a, &b, out));
    for (int m = 0; m < MQ_COUNT; ++m) {
        CHECK(!memcmp(out[m].image.rgb, first[m].image.rgb, sizeof(a.rgb)));
        CHECK(!memcmp(out[m].decisions, first[m].decisions, sizeof(out[m].decisions)));
        CHECK(!memcmp(out[m].counts, first[m].counts, sizeof(out[m].counts)));
        CHECK(out[m].global_rescues == first[m].global_rescues);
    }

    memset(first, 0xa5, sizeof(first));
    memset(out, 0xa5, sizeof(out));
    --a.width;
    CHECK(!compare_motion(&a, &b, out));
    ++a.width;
    --b.height;
    CHECK(!compare_motion(&a, &b, out));
    ++b.height;
    for (int i = 0; i < 3; ++i) {
        b.time_us = a.time_us - 1 + i;
        CHECK(!compare_motion(&a, &b, out));
    }
    CHECK(!memcmp(out, first, sizeof(out)));
}

/* Keep these controls out of the paired report. Six horizontal steps
   span twelve pixels, beyond the full estimator's eight-pixel radius. */
static void test_additional_pairs(void)
{
    const Region safe = {8, 8, WIDTH-8, HEIGHT-8, REGION_RECTANGLE};
    const uint64_t reversed_sae[MQ_COUNT] = {
        [MQ_FULL] = 52736, [MQ_HALF] = 74816, [MQ_HIERARCHICAL] = 60248
    };
    for (int i = 0; i < 3; ++i) {
        Image a, b, ref;
        MotionPrediction out[MQ_COUNT];
        Scene scene = i == 2 ? OCCLUDER : HORIZONTAL;
        int t = i == 2 ? 1 : 3;
        render(scene, i ? 2*t : 0, &a);
        render(scene, i ? 0 : 2*t, &b);
        render(scene, t, &ref);
        a.time_us = 0;
        b.time_us = 2 * ref.time_us;
        CHECK(compare_motion(&a, &b, out));
        printf("Synthetic %s (%s SAE, full/half/hierarchical):",
               i == 0 ? "+12" : i == 1 ? "-12" : "reversed occluder",
               i == 2 ? "full frame" : "48x32 center");
        for (int m = 0; m < MQ_COUNT; ++m) {
            Score result;
            CHECK(score(&out[m].image, &ref, i == 2 ? full : safe, &result));
            printf(" %" PRIu64, result.sae);
            if (i == 2) {
                CHECK(result.sae == reversed_sae[m]);
            } else if (m != MQ_FULL) {
                BlockEstimate center = out[m].blocks[2][2];
                CHECK(center.d.x == (i ? -12 : 12) && center.d.y == 0);
                CHECK(center.confidence == STRONG && result.sae == 0);
            }
        }
        putchar('\n');
    }
}

/* A better frame total can hide a worse strip. Lock down the observations
   behind the comparison so changes to confidence require a fresh review. */
static void test_sensitive_regions(void)
{
    Image a, b, ref;
    MotionPrediction out[MQ_COUNT];
    Region areas[3];
    Score strip, frame;
    const uint64_t strip_sae[] = { 8826, 5192, 8826 };
    const uint64_t frame_sae[] = { 39480, 48858, 45852 };
    render(OCCLUDER, 2, &a);
    render(OCCLUDER, 4, &b);
    render(OCCLUDER, 3, &ref);
    occluder_regions(3, areas);
    CHECK(compare_motion(&a, &b, out));
    for (int m = 0; m < MQ_COUNT; ++m) {
        CHECK(score(&out[m].image, &ref, areas[2], &strip));
        CHECK(score(&out[m].image, &ref, full, &frame));
        CHECK(strip.sae == strip_sae[m] && frame.sae == frame_sae[m]);
        for (int y = 2; y <= 3; ++y) {
            BlockEstimate block = out[m].blocks[y][2];
            CHECK(block.d.x == 4 && block.d.y == 0);
            CHECK(block.confidence == (m == MQ_HALF ? STRONG : WEAK));
        }
    }

    render(SUBPIXEL, 0, &a);
    render(SUBPIXEL, 2, &b);
    CHECK(compare_motion(&a, &b, out));
    for (int x = 0; x < BLOCKS_X; x += BLOCKS_X - 1) {
        BlockEstimate seed = out[MQ_HALF].blocks[BLOCKS_Y - 1][x];
        BlockEstimate refined = out[MQ_HIERARCHICAL].blocks[BLOCKS_Y - 1][x];
        CHECK(seed.confidence != STRONG && refined.confidence == STRONG);
        CHECK(refined.d.x == -12 && refined.d.y == 8);
    }
    CHECK(out[MQ_HALF].global_rescues == 3068);
    CHECK(out[MQ_HIERARCHICAL].global_rescues == 2942);
}

int main(void)
{
    test_isolation();
    test_fields();
    test_reconstruction();
    test_additional_pairs();
    test_sensitive_regions();
    return EXIT_SUCCESS;
}
