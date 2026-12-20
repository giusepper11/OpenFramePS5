#include "robust.h"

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
    Image image;
    uint8_t decisions[WIDTH * HEIGHT];
    uint8_t confidence[WIDTH * HEIGHT];
} Result;

static void evaluate(const Image *a, const Image *b, Result *out, Workspace *work)
{
    Image first, last;
    memcpy(&first, a, sizeof(first));
    memcpy(&last, b, sizeof(last));
    CHECK(predict_robust(a, b, &out->image, out->decisions, out->confidence, work));
    CHECK(memcmp(a, &first, sizeof(first)) == 0 && memcmp(b, &last, sizeof(last)) == 0);
    CHECK(out->image.width == WIDTH && out->image.height == HEIGHT);
    CHECK(out->image.time_us == a->time_us + (b->time_us - a->time_us) / 2);
}

static void check_fractional(const Result *out, const Image *a, const Image *ref)
{
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int i = y * WIDTH + x;
            /* Shifts of (+/-1.5, -/+0.5) need two columns and one row. */
            bool valid = x >= 2 && x < WIDTH - 2 && y >= 1 && y < HEIGHT - 1;
            CHECK(out->confidence[i] == STRONG);
            CHECK(out->decisions[i] == (valid ? RESAMPLED : FALLBACK));
            const Image *expected = valid ? ref : a;
            CHECK(memcmp(out->image.rgb[y][x], expected->rgb[y][x], CHANNELS) == 0);
        }
    }
}

static void test_protocol_pairs(void)
{
    Image a, b, adaptive, ref;
    uint8_t decisions[WIDTH * HEIGHT];
    Result out;
    Workspace work;
    for (int s = STILL; s < SCENE_COUNT; ++s) {
        for (int t = 1; t < LAST_FRAME; t += 2) {
            if (s == CUT && t == 3)
                continue;
            render((Scene)s, t - 1, &a);
            render((Scene)s, t + 1, &b);
            CHECK(predict_adaptive(&a, &b, &adaptive, decisions, &work));
            evaluate(&a, &b, &out, &work);
            for (int i = 0; i < WIDTH * HEIGHT; ++i) {
                if (s == REPEATED) {
                    CHECK(out.confidence[i] == AMBIGUOUS);
                    CHECK(out.decisions[i] == STATIONARY);
                }
                if (decisions[i] == FALLBACK)
                    continue;
                CHECK(out.decisions[i] == decisions[i]);
                CHECK(memcmp(out.image.rgb[i / WIDTH][i % WIDTH],
                             adaptive.rgb[i / WIDTH][i % WIDTH], CHANNELS) == 0);
            }
            if (s != SUBPIXEL)
                continue;

            Score before, after;
            render(SUBPIXEL, t, &ref);
            CHECK(score(&adaptive, &ref, interior, &before));
            CHECK(score(&out.image, &ref, interior, &after));
            CHECK(after.sae == 0 && before.sae > 0);
            check_fractional(&out, &a, &ref);
            for (int top = 0; top < HEIGHT; top += BLOCK)
                for (int left = 0; left < WIDTH; left += BLOCK) {
                    BlockEstimate block = estimate_block(&a, &b, left, top);
                    CHECK(block.d.x == 3 && block.d.y == -1);
                    CHECK(block.costs.best == 0 && block.costs.ties == 1);
                }
            b.time_us = 100;
            a.time_us = 103;
            evaluate(&b, &a, &out, &work);
            check_fractional(&out, &b, &ref);
        }
    }
}

/* A one-column endpoint shift gives a horizontal half-pixel footprint.
 * At (23,23) the two A texels are (2,181,141) and (43,181,158).
 * Shifted B adds either a uniform bias or an isolated outlier. */
static void check_thresholds(int bias, int outlier, Confidence confidence, uint8_t decision)
{
    Image a = { .width = WIDTH, .height = HEIGHT, .time_us = 1 }, b = a;
    b.time_us = 3;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            a.rgb[y][x][0] = (uint8_t)(41 * x % 225);
            a.rgb[y][x][1] = (uint8_t)(47 * y % 225);
            a.rgb[y][x][2] = (uint8_t)((17 * x + 29 * y) % 225);
            if (x + 1 < WIDTH)
                for (int c = 0; c < CHANNELS; ++c)
                    b.rgb[y][x + 1][c] = (uint8_t)(a.rgb[y][x][c] + bias);
        }
    }
    for (int c = 0; c < CHANNELS; ++c)
        b.rgb[23][24][c] += (uint8_t)outlier;

    Workspace work;
    Result out;
    evaluate(&a, &b, &out, &work);
    BlockEstimate block = estimate_block(&a, &b, 16, 16);
    CHECK(block.d.x == 1 && block.d.y == 0 && block.confidence == confidence);
    CHECK(block.costs.best == bias * BLOCK * BLOCK * CHANNELS + outlier * CHANNELS);
    CHECK(out.confidence[23 * WIDTH + 23] == confidence);
    CHECK(out.decisions[23 * WIDTH + 23] == decision);
    const int rounded[] = { 23, 181, 150 };
    for (int c = 0; c < CHANNELS; ++c) {
        int blended = (a.rgb[23][23][c] + b.rgb[23][23][c]) / 2;
        int sampled = rounded[c] + (bias + outlier / 2) / 2;
        CHECK(out.image.rgb[23][23][c] == (decision == BLENDED ? blended : sampled));
    }
}

static void test_reuse_and_rejection(void)
{
    Image a, b;
    Result first, out;
    Workspace work;
    render(SUBPIXEL, 2, &a);
    render(SUBPIXEL, 4, &b);
    evaluate(&a, &b, &first, &work);
    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    evaluate(&a, &b, &out, &work);
    const int samples = MARGIN * MARGIN * CHANNELS;
    BlockEstimate corner = estimate_block(&a, &b, 0, HEIGHT - BLOCK);
    CHECK(corner.d.x == -8 && corner.d.y == -8);
    CHECK(corner.costs.best == 255 * samples && corner.costs.second == corner.costs.best);
    CHECK(corner.costs.ties == MOTION_CANDIDATES && corner.confidence == AMBIGUOUS);
    for (int i = 0; i < WIDTH * HEIGHT; ++i) {
        CHECK(out.confidence[i] == AMBIGUOUS);
        CHECK(out.decisions[i] == BLENDED);
        for (int c = 0; c < CHANNELS; ++c)
            CHECK(out.image.rgb[i / WIDTH][i % WIDTH][c] == 127);
    }
    render(SUBPIXEL, 2, &a);
    render(SUBPIXEL, 4, &b);
    evaluate(&a, &b, &out, &work);
    CHECK(memcmp(first.image.rgb, out.image.rgb, sizeof(out.image.rgb)) == 0);
    CHECK(memcmp(first.decisions, out.decisions, sizeof(out.decisions)) == 0);
    CHECK(memcmp(first.confidence, out.confidence, sizeof(out.confidence)) == 0);

    memset(&out, 0xa5, sizeof(out));
    memset(&first, 0xa5, sizeof(first));
    CHECK(!predict_robust(&a, &b, &out.image, out.decisions, NULL, &work));
    CHECK(!predict_robust(&a, &b, &out.image, out.decisions, out.decisions, &work));
    CHECK(!predict_robust(&a, &b, &out.image, out.decisions, (uint8_t *)&a.rgb, &work));
    CHECK(memcmp(&out, &first, sizeof(out)) == 0);
    a.height--;
    CHECK(!predict_robust(&a, &b, &out.image, out.decisions, out.confidence, &work));
    CHECK(memcmp(&out, &first, sizeof(out)) == 0);
    a.height++;
    b.time_us = a.time_us + 1;
    CHECK(!predict_robust(&a, &b, &out.image, out.decisions, out.confidence, &work));
    CHECK(memcmp(&out, &first, sizeof(out)) == 0);
}

int main(void)
{
    const int samples = BLOCK * BLOCK * CHANNELS;
    CHECK(block_confidence((MotionCosts){ 6 * samples, 8 * samples - 1, 1 }, samples) == AMBIGUOUS);
    CHECK(block_confidence((MotionCosts){ 6 * samples, 8 * samples, 1 }, samples) == STRONG);
    CHECK(block_confidence((MotionCosts){ 6 * samples + 1, 8 * samples + 1, 1 }, samples) == WEAK);
    test_protocol_pairs();
    check_thresholds(6, 0, STRONG, RESAMPLED);
    check_thresholds(7, 0, WEAK, BLENDED);
    check_thresholds(0, 24, STRONG, RESAMPLED);
    check_thresholds(0, 26, STRONG, BLENDED);
    test_reuse_and_rejection();
    return EXIT_SUCCESS;
}
