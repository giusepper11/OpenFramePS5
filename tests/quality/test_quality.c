#include "quality.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void test_fixtures(void)
{
    Image a, b;
    render(STILL, 0, &a);
    CHECK(a.rgb[0][0][0] == 64 && a.rgb[0][0][1] == 64 && a.rgb[0][0][2] == 0);
    render(HORIZONTAL, 1, &b);
    CHECK(memcmp(a.rgb[0][0], b.rgb[0][2], CHANNELS) == 0);
    render(VERTICAL, 1, &b);
    CHECK(memcmp(a.rgb[0][0], b.rgb[2][0], CHANNELS) == 0);
    render(DIAGONAL, 6, &b);
    CHECK(memcmp(a.rgb[0][0], b.rgb[12][12], CHANNELS) == 0);

    render(HORIZONTAL, 3, &a);
    render(HUD, 3, &b);
    int changed = 0;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            if (memcmp(a.rgb[y][x], b.rgb[y][x], CHANNELS) != 0) {
                ++changed;
                CHECK(hud_pixel(x, y));
                for (int c = 0; c < CHANNELS; ++c)
                    CHECK(b.rgb[y][x][c] == 255);
            }
        }
    }
    CHECK(changed == 44 && hud_pixel(31, 18) && hud_pixel(37, 24));
    render(CUT, 2, &a);
    render(CUT, 3, &b);
    CHECK(a.rgb[0][0][0] == 64 && b.rgb[0][0][0] == 191);
    CHECK(a.rgb[0][0][2] == 0 && b.rgb[0][0][2] == 255);
}

static bool contains(Region region, int x, int y)
{
    return x >= region.x0 && x < region.x1 && y >= region.y0 && y < region.y1;
}

static bool covers(int index, int x, int y)
{
    /* Translate back into the rectangle's frame-zero coordinates. */
    x -= 2 * index;
    return x >= 12 && x < 28 && y >= 16 && y < 32;
}

static void check_texture(const uint8_t pixel[CHANNELS], int u, int v, bool invert)
{
    const int texture[] = { 17 * u % 256, 29 * v % 256, (7 * u + 13 * v) % 256 };
    for (int c = 0; c < CHANNELS; ++c)
        CHECK(pixel[c] == (invert ? 255 - texture[c] : texture[c]));
}

static void test_new_fixtures(void)
{
    Image split, occluder;
    for (int i = 0; i <= LAST_FRAME; ++i) {
        render(SPLIT, i, &split);
        render(OCCLUDER, i, &occluder);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                bool foreground = covers(i, x, y);
                check_texture(split.rgb[y][x], x + 64 + (y < 24 ? -2 * i : 2 * i),
                              y + 64, false);
                check_texture(occluder.rgb[y][x], x + 64 + (foreground ? -12 - 2 * i : 2 * i),
                              y + 64, foreground);
            }
        }
    }
}

static void check_mutations(const Image *reference, const Region regions[],
                            const unsigned counts[], const int points[][2], int size)
{
    for (int i = 0; i < size; ++i) {
        Image modified = *reference;
        modified.rgb[points[i][1]][points[i][0]][1] ^= 1;
        for (int j = 0; j < size; ++j) {
            Score result;
            CHECK(score(&modified, reference, regions[j], &result));
            CHECK(result.samples == counts[j] * CHANNELS);
            CHECK(result.sae == (unsigned)(i == j) && result.sse == result.sae &&
                  result.max_abs == result.sae);
        }
        Score result;
        CHECK(score(&modified, reference, full, &result) && result.sae == 1);
    }
}

static void test_masks(void)
{
    Image reference;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            bool dilated = false;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                    dilated |= hud_pixel(x + dx, y + dy);
            CHECK(ring_pixel(x, y) == (dilated && !hud_pixel(x, y)));
            CHECK(contains(upper, x, y) == (contains(interior, x, y) && y < 24));
            CHECK(contains(lower, x, y) == (contains(interior, x, y) && y >= 24));
        }
    }
    const Region hud_regions[] = { overlay, ring };
    const unsigned hud_counts[] = { 44, 112 };
    const int hud_points[][2] = { { 31, 18 }, { 29, 16 } };
    render(HUD, 3, &reference);
    check_mutations(&reference, hud_regions, hud_counts, hud_points, 2);
    const Region split_regions[] = { upper, lower };
    const unsigned split_counts[] = { 1120, 1120 };
    const int split_points[][2] = { { 4, 23 }, { 4, 24 } };
    render(SPLIT, 3, &reference);
    check_mutations(&reference, split_regions, split_counts, split_points, 2);

    for (int target = 1; target < LAST_FRAME; target += 2) {
        Region regions[3];
        occluder_regions(target, regions);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                bool foreground = covers(target, x, y);
                bool hidden_a = covers(target - 1, x + 2, y);
                bool hidden_b = covers(target + 1, x - 2, y);
                CHECK(contains(regions[0], x, y) == foreground);
                CHECK(contains(regions[1], x, y) == (!foreground && !hidden_a && hidden_b));
                CHECK(contains(regions[2], x, y) == (!foreground && hidden_a && !hidden_b));
            }
        }
        if (target == 3) {
            CHECK(regions[0].x0 == 18 && regions[0].x1 == 34);
            CHECK(regions[1].x0 == 34 && regions[1].x1 == 38);
            CHECK(regions[2].x0 == 14 && regions[2].x1 == 18);
            for (int i = 0; i < 3; ++i)
                CHECK(regions[i].y0 == 16 && regions[i].y1 == 32);
        }
        const unsigned counts[] = { 256, 64, 64 };
        const int points[][2] = { { 12 + 2 * target, 16 }, { 28 + 2 * target, 16 },
                                  { 8 + 2 * target, 16 } };
        render(OCCLUDER, target, &reference);
        check_mutations(&reference, regions, counts, points, 3);
    }
}

static void test_global_hud(void)
{
    Image a, b, reference, prediction;
    const uint64_t ring_sae[] = { 10412, 9644, 7852 };
    const uint64_t full_sae[] = { 25484, 25544, 19618 };
    for (int target = 1; target < LAST_FRAME; target += 2) {
        render(HUD, target - 1, &a);
        render(HUD, target, &reference);
        render(HUD, target + 1, &b);
        predict(MOTION, &a, &b, &prediction);
        int reticle_changed = 0, ring_changed = 0;
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                if (memcmp(prediction.rgb[y][x], reference.rgb[y][x], CHANNELS) == 0)
                    continue;
                reticle_changed += hud_pixel(x, y);
                if (ring_pixel(x, y)) {
                    ++ring_changed;
                    CHECK(memcmp(a.rgb[y][x], b.rgb[y][x], CHANNELS) != 0);
                }
            }
        }
        CHECK(reticle_changed == 28 && ring_changed == 48);
        Score result;
        CHECK(score(&prediction, &reference, ring, &result) && result.sae == ring_sae[target / 2]);
        CHECK(score(&prediction, &reference, full, &result) && result.sae == full_sae[target / 2]);
    }
}

static void test_planning(void)
{
    const uint64_t times[] = { 0, 16666, 33333, 50000, 66666, 83333, 100000 };
    const uint64_t midpoints[] = { 16666, 49999, 83333 };
    Image a, b, ref;
    of_plan plan;
    render(STILL, 0, &a);
    CHECK(plan_pair(NULL, &a, &plan) && plan.timestamp_us == 0);
    for (int i = 0; i < LAST_FRAME; i += 2) {
        render(STILL, i, &a);
        render(STILL, i + 1, &ref);
        render(STILL, i + 2, &b);
        CHECK(a.time_us == times[i] && ref.time_us == times[i+1] && b.time_us == times[i+2]);
        CHECK(plan_pair(&a, &b, &plan) && plan.timestamp_us == midpoints[i/2]);
    }
    render(CUT, 4, &a);
    CHECK(plan_pair(NULL, &a, &plan) && plan.timestamp_us == 66666);
    render(CUT, 6, &b);
    CHECK(plan_pair(&a, &b, &plan) && plan.timestamp_us == 83333);
    CHECK(!plan_pair(&b, &a, &plan));
    --a.width;
    CHECK(!plan_pair(&a, &b, &plan));
}

static void test_static_and_rounding(void)
{
    Image a, b, out;
    render(STILL, 0, &a);
    render(STILL, 2, &b);
    for (int m = 0; m < METHOD_COUNT; ++m) {
        Shift d = predict((Method)m, &a, &b, &out);
        CHECK(d.x == 0 && d.y == 0 && memcmp(out.rgb, a.rgb, sizeof(a.rgb)) == 0);
    }
    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    Shift tie = predict(MOTION, &a, &b, &out);
    CHECK(tie.x == 0 && tie.y == 0);
    a.rgb[0][0][1] = 255;
    predict(REPEAT, &a, &b, &out);
    CHECK(out.rgb[0][0][0] == 0);
    predict(BLEND, &a, &b, &out);
    CHECK(out.rgb[0][0][0] == 127 && out.rgb[0][0][1] == 255);
}

static void test_translations(void)
{
    Image a, b, ref, out;
    for (int s = HORIZONTAL; s <= DIAGONAL; ++s) {
        int dx = s == VERTICAL ? 0 : 2;
        int dy = s == HORIZONTAL ? 0 : 2;
        for (int i = 0; i < LAST_FRAME; i += 2) {
            render((Scene)s, i, &a);
            render((Scene)s, i + 1, &ref);
            render((Scene)s, i + 2, &b);
            for (int m = 0; m < METHOD_COUNT; ++m) {
                Score result;
                Shift d = predict((Method)m, &a, &b, &out);
                CHECK(score(&out, &ref, interior, &result));
                CHECK((result.sse == 0) == (m == MOTION));
                if (m == MOTION) {
                    CHECK(d.x == dx && d.y == dy);
                    for (int c = 0; c < CHANNELS; ++c) {
                        CHECK(out.rgb[0][0][c] == (a.rgb[0][0][c] + b.rgb[dy][dx][c]) / 2);
                        CHECK(out.rgb[47][63][c] ==
                              (a.rgb[47-dy][63-dx][c] + b.rgb[47][63][c]) / 2);
                    }
                }
            }
        }
    }
}

static void test_scores(void)
{
    Image a, b;
    Score result;
    render(HUD, 1, &a);
    b = a;
    b.rgb[18][31][0] -= 3;
    const Region regions[] = { full, interior, overlay };
    const int counts[] = { 9216, 6720, 132 };
    for (int i = 0; i < 3; ++i) {
        CHECK(score(&b, &a, regions[i], &result));
        CHECK(result.samples == (uint64_t)counts[i] && result.sae == 3);
        CHECK(result.sse == 9 && result.max_abs == 3);
    }
    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    CHECK(score(&b, &a, full, &result));
    CHECK(result.sae == 9216u * 255 && result.sse == 9216u * 65025 && result.max_abs == 255);

    const Region invalid[] = {
        { 0, 0, 0, 2, REGION_RECTANGLE }, { -1, 0, 4, 4, REGION_RECTANGLE },
        { 0, 0, WIDTH, HEIGHT+1, REGION_RECTANGLE }, { 0, 0, 2, 2, REGION_HUD }
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        CHECK(!score(&a, &b, invalid[i], &result));
    --a.width;
    CHECK(!score(&a, &b, full, &result));
    CHECK(result.samples == 9216 && result.max_abs == 255);
}

static void test_isolation(void)
{
    Image a, b, ref, before, after;
    render(DIAGONAL, 2, &a);
    render(DIAGONAL, 4, &b);
    const Image original_a = a, original_b = b;
    for (int m = 0; m < METHOD_COUNT; ++m) {
        Score result;
        predict((Method)m, &a, &b, &before);
        ref = before;
        CHECK(score(&before, &ref, full, &result) && result.sse == 0);
        ref.rgb[0][0][0] ^= 1;
        predict((Method)m, &a, &b, &after);
        CHECK(memcmp(before.rgb, after.rgb, sizeof(before.rgb)) == 0);
        CHECK(score(&after, &ref, full, &result) && result.sse == 1);
        CHECK(memcmp(a.rgb, original_a.rgb, sizeof(a.rgb)) == 0);
        CHECK(memcmp(b.rgb, original_b.rgb, sizeof(b.rgb)) == 0);
    }
}

int main(void)
{
    test_fixtures();
    test_new_fixtures();
    test_masks();
    test_global_hud();
    test_planning();
    test_static_and_rounding();
    test_translations();
    test_scores();
    test_isolation();
    return EXIT_SUCCESS;
}
