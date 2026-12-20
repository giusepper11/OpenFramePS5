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

enum {
    ROW_BYTES = WIDTH * CHANNELS,
    STRIDE = ROW_BYTES + 5,
    MIN_SPAN = (HEIGHT - 1) * STRIDE + ROW_BYTES,
    DECISION_BYTES = WIDTH * HEIGHT,
    SENTINEL = 0xa5
};

static uint8_t pixels[MIN_SPAN + DECISION_BYTES];
static uint8_t rgb[STRIDE * HEIGHT + 1];
static uint8_t decisions[DECISION_BYTES + 1];
static struct {
    Workspace field;
    uint8_t tail[MIN_SPAN];
} scratch;

static const LocalInput input = {
    pixels, { WIDTH, HEIGHT, RGB8, STRIDE, MIN_SPAN }, 0
};
static const LocalOutput output = {
    rgb + 1, { WIDTH, HEIGHT, RGB8, STRIDE, MIN_SPAN }, 123,
    decisions, DECISION_BYTES
};

static void check_sentinel(const void *storage, size_t bytes)
{
    const unsigned char *data = storage;
    for (size_t i = 0; i < bytes; ++i)
        CHECK(data[i] == SENTINEL);
}

static void reject(const char *reason, LocalInput a, LocalInput b, LocalOutput *out,
                   Workspace *work, size_t work_bytes)
{
    unsigned char before[sizeof(LocalOutput)];
    static uint8_t pixels_before[sizeof(pixels)];
    if (out)
        memcpy(before, out, sizeof(before));
    memcpy(pixels_before, pixels, sizeof(pixels));
    memset(rgb, SENTINEL, sizeof(rgb));
    memset(decisions, SENTINEL, sizeof(decisions));
    memset(&scratch, SENTINEL, sizeof(scratch));
    if (local_midpoint(a, b, out, work, work_bytes)) {
        fprintf(stderr, "accepted invalid %s\n", reason);
        exit(EXIT_FAILURE);
    }
    if (out)
        CHECK(memcmp(out, before, sizeof(before)) == 0);
    CHECK(memcmp(pixels, pixels_before, sizeof(pixels)) == 0);
    check_sentinel(rgb, sizeof(rgb));
    check_sentinel(decisions, sizeof(decisions));
    check_sentinel(&scratch, sizeof(scratch));
}

static void test_padded_views(void)
{
    LocalInput a = input, b = input;
    LocalOutput out = output;
    a.time_us = UINT64_MAX - 3;
    b.time_us = UINT64_MAX;

    /* Synthetic pixels shared by both read-only views. */
    for (size_t y = 0; y < HEIGHT; ++y)
        for (size_t x = 0; x < ROW_BYTES; ++x)
            pixels[y * STRIDE + x] = (uint8_t)(x * 3 + y * 7);
    memset(rgb, SENTINEL, sizeof(rgb));
    memset(decisions, SENTINEL, sizeof(decisions));

    CHECK(local_midpoint(a, b, &out, &scratch.field, sizeof(scratch.field)));
    CHECK(out.time_us == UINT64_MAX - 2);
    check_sentinel(rgb, 1);
    for (size_t y = 0; y < HEIGHT; ++y) {
        const size_t offset = y * STRIDE;
        CHECK(memcmp(out.data + offset, pixels + offset, ROW_BYTES) == 0);
        check_sentinel(out.data + offset + ROW_BYTES, STRIDE - ROW_BYTES);
    }
    for (size_t i = 0; i < DECISION_BYTES; ++i)
        CHECK(decisions[i] == STATIONARY);
    check_sentinel(decisions + DECISION_BYTES, 1);

    a.time_us = 0;
    CHECK(local_midpoint(a, b, &out, &scratch.field, sizeof(scratch.field)));
    CHECK(out.time_us == UINT64_MAX / 2);
}

static void test_invalid_views(void)
{
    LocalInput a = input, b = input;
    LocalOutput out = output;
    b.time_us = 2;

#define REJECT(reason) reject(reason, a, b, &out, &scratch.field, sizeof(scratch.field))
    a.layout.width = WIDTH - 1;
    REJECT("input width");
    a = input;
    b.layout.height = HEIGHT + 1;
    REJECT("input height");
    b.layout = input.layout;
    b.layout.format = (Format)0;
    REJECT("input format");
    b.layout = input.layout;
    out.layout.format = (Format)0;
    REJECT("output format");
    out = output;
    a.layout.stride = ROW_BYTES - 1;
    REJECT("input stride");
    a = input;
    b.layout.bytes = MIN_SPAN - 1;
    REJECT("input span");
    b.layout = input.layout;
    out.layout.bytes = MIN_SPAN - 1;
    REJECT("output span");
    out = output;
    a.layout.stride = SIZE_MAX;
    a.layout.bytes = SIZE_MAX;
    REJECT("overflowing stride");
    a = input;
    out.decision_bytes = DECISION_BYTES - 1;
    REJECT("decision span");
    out = output;

    a.data = NULL;
    REJECT("null input");
    a = input;
    out.data = NULL;
    REJECT("null output pixels");
    out = output;
    out.decisions = NULL;
    REJECT("null decisions");
    out = output;
    reject("null output", a, b, NULL, &scratch.field, sizeof(scratch.field));
    reject("null workspace", a, b, &out, NULL, sizeof(scratch.field));
    reject("short workspace", a, b, &out, &scratch.field, sizeof(scratch.field) - 1);

    a.time_us = 3;
    REJECT("reversed interval");
    a.time_us = UINT64_MAX;
    b.time_us = UINT64_MAX;
    REJECT("zero interval at maximum");
    a.time_us = UINT64_MAX - 1;
    REJECT("one-microsecond interval at maximum");
    a.time_us = UINT64_MAX;
    b.time_us = 0;
    REJECT("reversed interval across the timestamp range");
    a = input;
    b.time_us = 2;

    a.data = rgb;
    REJECT("partially overlapping input and output pixels");
    a = input;
    b.data = rgb;
    REJECT("partially overlapping second input and output pixels");
    b.data = pixels;
    out.decisions = rgb + 2;
    REJECT("overlapping output pixels and decisions");
    out.decisions = pixels + MIN_SPAN - 1;
    REJECT("overlapping input and decisions");
    out = output;
    a.data = (const uint8_t *)&scratch + sizeof(scratch.field) - 1;
    REJECT("overlapping input and workspace");
    a = input;
    out.data = (uint8_t *)&scratch + sizeof(scratch.field) - 1;
    REJECT("overlapping output pixels and workspace");
    out = output;
    out.decisions = (uint8_t *)&scratch + sizeof(scratch.field) - 1;
    REJECT("overlapping decisions and workspace");
#undef REJECT
}

int main(void)
{
    test_padded_views();
    test_invalid_views();
    return EXIT_SUCCESS;
}
