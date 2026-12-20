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
    Image image;
    uint8_t decisions[WIDTH * HEIGHT];
} Result;

static void evaluate(const Image *a, const Image *b, Result *out, Workspace *work)
{
    Image first, last;
    memcpy(&first, a, sizeof(first));
    memcpy(&last, b, sizeof(last));
    CHECK(predict_adaptive(a, b, &out->image, out->decisions, work));
    CHECK(memcmp(a, &first, sizeof(first)) == 0 && memcmp(b, &last, sizeof(last)) == 0);
    CHECK(out->image.width == WIDTH && out->image.height == HEIGHT);
    CHECK(out->image.time_us == a->time_us + (b->time_us - a->time_us) / 2);
}

static void test_protocol_pairs(void)
{
    Workspace work;
    Result local, adaptive;
    Image a, b, ref;
    for (int s = STILL; s <= OCCLUDER; ++s) {
        for (int t = 1; t < LAST_FRAME; t += 2) {
            if (s == CUT && t == 3)
                continue;
            render((Scene)s, t - 1, &a);
            render((Scene)s, t + 1, &b);
            CHECK(predict_local(&a, &b, &local.image, local.decisions, &work));
            evaluate(&a, &b, &adaptive, &work);
            for (int i = 0; i < WIDTH * HEIGHT; ++i) {
                if (local.decisions[i] == FALLBACK && s == OCCLUDER)
                    continue;
                CHECK(local.decisions[i] == adaptive.decisions[i]);
                CHECK(memcmp(local.image.rgb[i / WIDTH][i % WIDTH],
                             adaptive.image.rgb[i / WIDTH][i % WIDTH], CHANNELS) == 0);
            }
            if (s != OCCLUDER)
                continue;

            render(OCCLUDER, t, &ref);
            Region regions[3];
            occluder_regions(t, regions);
            Score before, after;
            CHECK(score(&local.image, &ref, full, &before));
            CHECK(score(&adaptive.image, &ref, full, &after));
            CHECK(after.sse < before.sse);
            CHECK(score(&adaptive.image, &ref, regions[0], &after) && after.sae == 0);
            for (int k = 1; k <= 2; ++k) {
                CHECK(score(&local.image, &ref, regions[k], &before));
                CHECK(score(&adaptive.image, &ref, regions[k], &after));
                CHECK(after.samples == 64 * CHANNELS && after.sae < before.sae);
            }
        }
    }
}

/* Turn horizontal motion into vertical motion. Crop the old width to
 * HEIGHT and repeat the first 16 background rows to fill the new width. */
static void transpose(Image *image)
{
    const Image original = *image;
    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x)
            memcpy(image->rgb[y][x], original.rgb[x % HEIGHT][y], CHANNELS);
}

static void test_visibility(int target, bool vertical, bool reverse)
{
    Image a, b, ref;
    Result out;
    Workspace work;
    render(OCCLUDER, target + (reverse ? 1 : -1), &a);
    render(OCCLUDER, target + (reverse ? -1 : 1), &b);
    render(OCCLUDER, target, &ref);
    a.time_us = 100;
    b.time_us = 103;
    if (vertical) {
        transpose(&a);
        transpose(&b);
        transpose(&ref);
    }
    evaluate(&a, &b, &out, &work);
    CHECK(memcmp(out.image.rgb, ref.rgb, sizeof(ref.rgb)) == 0);

    /* Derive the two swept strips independently of the scorer. */
    int left = 12 + 2 * target;
    for (int y = 16; y < 32; ++y) {
        for (int x = left - 4; x < left; ++x) {
            int trailing = vertical ? x * WIDTH + y : y * WIDTH + x;
            int leading = trailing + (vertical ? 20 * WIDTH : 20);
            CHECK(out.decisions[trailing] == (reverse ? A_ONLY : B_ONLY));
            CHECK(out.decisions[leading] == (reverse ? B_ONLY : A_ONLY));
        }
    }
}

static void test_isolation(void)
{
    Image a, b;
    Workspace work;
    Result first, out;
    render(OCCLUDER, 2, &a);
    render(OCCLUDER, 4, &b);
    evaluate(&a, &b, &first, &work);

    memset(a.rgb, 0, sizeof(a.rgb));
    memset(b.rgb, 255, sizeof(b.rgb));
    evaluate(&a, &b, &out, &work);
    CHECK(memcmp(out.image.rgb, a.rgb, sizeof(a.rgb)) == 0);
    for (int i = 0; i < WIDTH * HEIGHT; ++i)
        CHECK(out.decisions[i] == FALLBACK);

    /* A strong translation alone cannot resolve two unclaimed samples. */
    render(HORIZONTAL, 0, &a);
    render(HORIZONTAL, 2, &b);
    b.rgb[20][32][0] ^= 1;
    evaluate(&a, &b, &out, &work);
    CHECK(out.decisions[20 * WIDTH + 30] == FALLBACK);
    CHECK(memcmp(out.image.rgb[20][30], a.rgb[20][30], CHANNELS) == 0);

    render(OCCLUDER, 2, &a);
    render(OCCLUDER, 4, &b);
    evaluate(&a, &b, &out, &work);
    CHECK(memcmp(first.image.rgb, out.image.rgb, sizeof(out.image.rgb)) == 0);
    CHECK(memcmp(first.decisions, out.decisions, sizeof(out.decisions)) == 0);

    memset(&out, 0xa5, sizeof(out));
    Result sentinel;
    memcpy(&sentinel, &out, sizeof(out));
    a.width--;
    CHECK(!predict_adaptive(&a, &b, &out.image, out.decisions, &work));
    CHECK(memcmp(&out, &sentinel, sizeof(out)) == 0);
    a.width++;
    b.time_us = a.time_us;
    CHECK(!predict_adaptive(&a, &b, &out.image, out.decisions, &work));
    CHECK(memcmp(&out, &sentinel, sizeof(out)) == 0);
}

int main(void)
{
    test_protocol_pairs();
    for (int t = 1; t < LAST_FRAME; t += 2) {
        test_visibility(t, false, false);
        test_visibility(t, false, true);
    }
    test_visibility(3, true, false);
    test_visibility(3, true, true);
    test_isolation();
    return EXIT_SUCCESS;
}
