#include "parity.h"
#include "robust.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAD_WIDTH = 127, PAD_HEIGHT = 73, PAD_OUT = 139, GUARD = 7,
       CAPACITY = PAD_OUT * PAD_HEIGHT + GUARD };

static const char *const kernel_names[KERNEL_COUNT] = { "copy", "blend", "subpixel" };
static const char *const channel_names[] = { "R", "G", "B", "upper byte" };
static const Shift offsets[] = { { 0, 0 }, { 3, -1 }, { -1, 0 }, { 0, 3 } };

typedef struct {
    uint32_t a[CAPACITY], b[CAPACITY], rgb[CAPACITY], mask[CAPACITY];
} Buffers;

typedef struct {
    const char *name;
    Dispatch layout;
    Pixels pixels;
    const Image *frames[2];
} Case;

typedef struct {
    unsigned dispatches;
    uint64_t rgb_bytes, mask_words, guard_words;
} Counts;

static uint32_t pack(unsigned r, unsigned g, unsigned b)
{
    return r | (g << 8) | (b << 16);
}

static unsigned channel(uint32_t word, unsigned c)
{
    return (word >> (8 * c)) & 255u;
}

static void fill(uint32_t *words, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        words[i] = GUARD_WORD;
}

static Case make_case(const char *name, Dispatch d, Buffers *buffers)
{
    const Pixels pixels = { buffers->a, buffers->b, buffers->rgb, buffers->mask,
        d.stride_a * d.height + GUARD, d.stride_b * d.height + GUARD,
        d.stride_out * d.height + GUARD };
    fill(buffers->a, pixels.words_a);
    fill(buffers->b, pixels.words_b);
    return (Case){ name, d, pixels, { NULL, NULL } };
}

static uint32_t mean(uint32_t a, uint32_t b)
{
    return pack((channel(a, 0) + channel(b, 0)) / 2,
                (channel(a, 1) + channel(b, 1)) / 2,
                (channel(a, 2) + channel(b, 2)) / 2);
}

/* The padded control uses only the distinct taps. The fixed-size fixtures
 * use sample_half() directly from the CPU quality lab. */
static bool padded_sample(const Dispatch *d, const uint32_t *words, uint32_t stride,
                          int x2, int y2, uint32_t *color)
{
    if (x2 < 0 || y2 < 0 || x2 > 2 * ((int)d->width - 1) || y2 > 2 * ((int)d->height - 1))
        return false;
    int nx = 1 + x2 % 2, ny = 1 + y2 % 2;
    unsigned sum[CHANNELS] = { 0 };
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            uint32_t word = words[(y2 / 2 + j) * stride + x2 / 2 + i];
            for (unsigned c = 0; c < CHANNELS; ++c)
                sum[c] += channel(word, c);
        }
    }
    unsigned taps = (unsigned)(nx * ny);
    *color = pack((sum[0] + taps / 2) / taps, (sum[1] + taps / 2) / taps,
                  (sum[2] + taps / 2) / taps);
    return true;
}

static bool reference_sample(const Case *test, bool second, int x2, int y2, uint32_t *color)
{
    if (test->frames[second]) {
        uint8_t rgb[CHANNELS];
        if (!sample_half(test->frames[second], x2, y2, rgb))
            return false;
        *color = pack(rgb[0], rgb[1], rgb[2]);
        return true;
    }
    return padded_sample(&test->layout, second ? test->pixels.b : test->pixels.a,
                         second ? test->layout.stride_b : test->layout.stride_a, x2, y2, color);
}

static uint32_t reconstruct(const Case *test, int x, int y, uint32_t fallback, uint32_t *mask)
{
    const Dispatch *d = &test->layout;
    uint32_t a, b;
    bool valid_a = reference_sample(test, false, 2 * x - d->dx, 2 * y - d->dy, &a);
    bool valid_b = reference_sample(test, true, 2 * x + d->dx, 2 * y + d->dy, &b);
    *mask = (valid_a ? 1u : 0u) | (valid_b ? 2u : 0u);
    if (valid_a && valid_b)
        return mean(a, b);
    if (valid_a)
        return a;
    return valid_b ? b : fallback;
}

static bool compare_word(Kernel kernel, const Case *test, size_t i, const char *field,
                         uint32_t expected, uint32_t actual)
{
    if (expected == actual)
        return true;
    const Dispatch *d = &test->layout;
    if (!field) {
        for (unsigned c = 0; c < sizeof(uint32_t); ++c) {
            if (channel(expected, c) == channel(actual, c))
                continue;
            field = channel_names[c];
            expected = channel(expected, c);
            actual = channel(actual, c);
            break;
        }
    }
    fprintf(stderr, "Mismatch %s case %s D=(%" PRId32 ",%" PRId32 ") at (%zu,%zu) %s: "
                    "expected %" PRIu32 ", got %" PRIu32 "\n",
            kernel_names[kernel], test->name, d->dx, d->dy,
            i % d->stride_out, i / d->stride_out, field, expected, actual);
    return false;
}

static uint32_t reference_rgb(Kernel kernel, const Case *test, const Image *baseline,
                              int x, int y, uint32_t *mask)
{
    const Dispatch *d = &test->layout;
    if (test->frames[0] && kernel != KERNEL_SUBPIXEL) {
        const uint8_t *rgb = baseline->rgb[y][x];
        return pack(rgb[0], rgb[1], rgb[2]);
    }
    uint32_t a = test->pixels.a[y * d->stride_a + x] & UINT32_C(0x00ffffff);
    if (kernel == KERNEL_COPY)
        return a;
    if (kernel == KERNEL_BLEND)
        return mean(a, test->pixels.b[y * d->stride_b + x]);
    return reconstruct(test, x, y, a, mask);
}

static bool compare(Compute *compute, Kernel kernel, const Case *test, Counts *counts,
                    bool inject_mismatch)
{
    const Dispatch *d = &test->layout;
    const Pixels *p = &test->pixels;
    if (compute_dispatch(compute, kernel, d, p) != DISPATCH_OK) {
        fprintf(stderr, "Dispatch failed for %s case %s\n", kernel_names[kernel], test->name);
        return false;
    }

    Image baseline;
    if (test->frames[0] && kernel != KERNEL_SUBPIXEL)
        predict(kernel == KERNEL_COPY ? REPEAT : BLEND, test->frames[0], test->frames[1], &baseline);
    for (size_t i = 0; i < p->words_out; ++i) {
        uint32_t expected = GUARD_WORD, mask = GUARD_WORD;
        uint32_t x = (uint32_t)(i % d->stride_out), y = (uint32_t)(i / d->stride_out);
        bool active = x < d->width && y < d->height;
        if (active)
            expected = reference_rgb(kernel, test, &baseline, (int)x, (int)y, &mask);
        if (inject_mismatch && i == 0)
            expected ^= 1u;
        if (!compare_word(kernel, test, i, active ? NULL : "RGB padding/guard word", expected, p->rgb[i]))
            return false;
        if (kernel == KERNEL_SUBPIXEL &&
            !compare_word(kernel, test, i, active ? "footprint mask" : "mask padding/guard word", mask, p->mask[i]))
            return false;
    }
    uint64_t pixels = (uint64_t)d->width * d->height;
    Counts *result = &counts[kernel];
    ++result->dispatches;
    result->rgb_bytes += CHANNELS * pixels;
    result->mask_words += kernel == KERNEL_SUBPIXEL ? pixels : 0;
    result->guard_words += (p->words_out - pixels) * (kernel == KERNEL_SUBPIXEL ? 2 : 1);
    return true;
}

static bool run_offsets(Compute *compute, Case *test, Counts *counts)
{
    for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
        test->layout.dx = offsets[i].x;
        test->layout.dy = offsets[i].y;
        if (!compare(compute, KERNEL_SUBPIXEL, test, counts, false))
            return false;
    }
    return true;
}

void pack_frame(const Image *frame, uint32_t *words, size_t stride)
{
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            const uint8_t *rgb = frame->rgb[y][x];
            words[y * stride + x] = pack(rgb[0], rgb[1], rgb[2]);
        }
    }
}

bool check_protocol_pairs(CheckPair check, void *context)
{
    unsigned eligible = 0, cuts = 0;
    for (int s = 0; s < SCENE_COUNT; ++s) {
        Scene scene = (Scene)s;
        for (int target = 1; target < LAST_FRAME; target += 2) {
            Image a, b;
            of_plan plan;
            bool reset = pair_crosses_cut(scene, target);
            render(scene, target - 1, &a);
            render(scene, target + 1, &b);
            if (!plan_pair(reset ? NULL : &a, &b, &plan)) {
                fprintf(stderr, "Unexpected protocol 5 plan for %s target %d\n", scene_names[s], target);
                return false;
            }
            if (reset) {
                ++cuts;
                continue;
            }
            char label[80];
            snprintf(label, sizeof(label), "%s target %d", scene_names[s], target);
            if (!check(context, label, &a, &b))
                return false;
            ++eligible;
        }
    }
    if (eligible != 50 || cuts != 1) {
        fprintf(stderr, "Unexpected protocol 5 counts: %u eligible pairs, %u cuts\n", eligible, cuts);
        return false;
    }
    printf("Synthetic protocol 5 (64x48): %u eligible pairs, %u cut skipped\n", eligible, cuts);
    return true;
}

typedef struct {
    Compute *compute;
    Buffers *buffers;
    Counts *counts;
    bool inject_mismatch;
} PixelRun;

static bool check_pixel_pair(void *context, const char *name, const Image *a, const Image *b)
{
    PixelRun *run = context;
    const Dispatch layout = { WIDTH, HEIGHT, WIDTH, WIDTH, WIDTH, 0, 0 };
    Case test = make_case(name, layout, run->buffers);
    test.frames[0] = a;
    test.frames[1] = b;
    pack_frame(a, run->buffers->a, WIDTH);
    pack_frame(b, run->buffers->b, WIDTH);
    return compare(run->compute, KERNEL_COPY, &test, run->counts, run->inject_mismatch) &&
           compare(run->compute, KERNEL_BLEND, &test, run->counts, false) &&
           run_offsets(run->compute, &test, run->counts);
}

static bool invalid_layout(Compute *compute, const Case *test, Dispatch d, Pixels pixels,
                           const char *description)
{
    fill(pixels.rgb, test->pixels.words_out);
    fill(pixels.mask, test->pixels.words_out);
    if (compute_dispatch(compute, KERNEL_SUBPIXEL, &d, &pixels) != DISPATCH_INVALID) {
        fprintf(stderr, "Dispatch did not reject %s\n", description);
        return false;
    }
    for (size_t i = 0; i < test->pixels.words_out; ++i)
        if (pixels.rgb[i] != GUARD_WORD || pixels.mask[i] != GUARD_WORD) {
            fprintf(stderr, "Dispatch modified output for %s at word %zu\n", description, i);
            return false;
        }
    return true;
}

static bool invalid_cases(Compute *compute, const Case *test)
{
    Dispatch layout = test->layout;
    Pixels pixels = test->pixels;
    layout.stride_a = layout.width - 1;
    if (!invalid_layout(compute, test, layout, pixels, "short input stride"))
        return false;
    pixels.words_out = test->layout.stride_out * test->layout.height - 1;
    if (!invalid_layout(compute, test, test->layout, pixels, "short output range"))
        return false;
    layout = test->layout;
    layout.width = 0;
    if (!invalid_layout(compute, test, layout, test->pixels, "zero width"))
        return false;
    layout = test->layout;
    layout.dx = INT32_MIN;
    return invalid_layout(compute, test, layout, test->pixels, "coordinate overflow");
}

static bool reverse_control(Compute *compute, Case test, Counts *counts)
{
    uint32_t rgb[CAPACITY], mask[CAPACITY];
    size_t bytes = test.pixels.words_out * sizeof(uint32_t);
    memcpy(rgb, test.pixels.rgb, bytes);
    memcpy(mask, test.pixels.mask, bytes);
    const uint32_t *first = test.pixels.a;
    test.pixels.a = test.pixels.b;
    test.pixels.b = first;
    size_t words = test.pixels.words_a;
    test.pixels.words_a = test.pixels.words_b;
    test.pixels.words_b = words;
    uint32_t stride = test.layout.stride_a;
    test.layout.stride_a = test.layout.stride_b;
    test.layout.stride_b = stride;
    test.layout.dx = -test.layout.dx;
    test.layout.dy = -test.layout.dy;
    test.name = "padded reversed";
    if (!compare(compute, KERNEL_SUBPIXEL, &test, counts, false))
        return false;
    for (uint32_t y = 0; y < test.layout.height; ++y) {
        for (uint32_t x = 0; x < test.layout.width; ++x) {
            size_t i = y * test.layout.stride_out + x;
            uint32_t swapped = ((mask[i] & 1u) << 1u) | ((mask[i] & 2u) >> 1u);
            if (!compare_word(KERNEL_SUBPIXEL, &test, i, "reversed footprint mask", swapped, test.pixels.mask[i]) ||
                (swapped && !compare_word(KERNEL_SUBPIXEL, &test, i, NULL, rgb[i], test.pixels.rgb[i])))
                return false;
        }
    }
    return true;
}

static bool padded_control(Compute *compute, Buffers *buffers, Counts *counts)
{
    const Dispatch d = { PAD_WIDTH, PAD_HEIGHT, 131, 137, PAD_OUT, 0, 0 };
    Case test = make_case("padded 127x73", d, buffers);
    for (unsigned y = 0; y < d.height; ++y) {
        for (unsigned x = 0; x < d.width; ++x) {
            buffers->a[y * d.stride_a + x] = pack((7 * x + y) % 256, (x + 29 * y) % 256, (x ^ y) % 256);
            buffers->b[y * d.stride_b + x] = pack((x + y) % 256, (11 * x + y) % 256, (y ^ (2 * x)) % 256);
        }
    }
    buffers->a[0] = UINT32_C(0xab000000) | pack(0, 255, 17);
    buffers->b[0] = UINT32_C(0xcd000000) | pack(255, 254, 22);
    buffers->b[1] = pack(0, 1, 21);
    buffers->b[d.stride_b] = pack(1, 2, 10);
    buffers->b[d.stride_b + 1] = pack(2, 3, 9);
    if (!invalid_cases(compute, &test) ||
        !compare(compute, KERNEL_COPY, &test, counts, false) ||
        !compare_word(KERNEL_COPY, &test, 0, NULL, pack(0, 255, 17), buffers->rgb[0]) ||
        !compare(compute, KERNEL_BLEND, &test, counts, false) ||
        !compare_word(KERNEL_BLEND, &test, 0, NULL, pack(127, 254, 19), buffers->rgb[0]) ||
        !run_offsets(compute, &test, counts))
        return false;
    test.layout.dx = 1;
    test.layout.dy = 1;
    size_t last = (d.height - 1) * d.stride_out + d.width - 1;
    if (!compare(compute, KERNEL_SUBPIXEL, &test, counts, false) ||
        !compare_word(KERNEL_SUBPIXEL, &test, 0, NULL, pack(65, 65, 16), buffers->rgb[0]) ||
        !compare_word(KERNEL_SUBPIXEL, &test, 0, "B-only footprint", 2, buffers->mask[0]) ||
        !compare_word(KERNEL_SUBPIXEL, &test, d.width - 1, "missing footprints", 0, buffers->mask[d.width - 1]) ||
        !compare_word(KERNEL_SUBPIXEL, &test, last, "A-only footprint", 1, buffers->mask[last]) ||
        !reverse_control(compute, test, counts))
        return false;
    puts("Synthetic 127x73 control: distinct strides, four rejected layouts, signed offsets and reversed endpoints");
    return true;
}

int main(int argc, char **argv)
{
    bool validate = false, inject_mismatch = false, motion = false;
    int arg = 1;
    for (; arg < argc && argv[arg][0] == '-'; ++arg) {
        if (!validate && strcmp(argv[arg], "--validate") == 0)
            validate = true;
        else if (!inject_mismatch && strcmp(argv[arg], "--inject-mismatch") == 0)
            inject_mismatch = true;
        else if (!motion && strcmp(argv[arg], "--motion") == 0)
            motion = true;
        else
            break;
    }
    if (argc - arg != KERNEL_COUNT) {
        fputs("Usage: openframe_vulkan_parity [--validate] [--inject-mismatch] COPY_SPV BLEND_SPV SUBPIXEL_SPV\n"
              "       openframe_vulkan_parity --motion [--inject-mismatch] BLOCK_SPV SCORE_SPV REDUCE_SPV\n", stderr);
        return EXIT_FAILURE;
    }
    const char *const shaders[KERNEL_COUNT] = { argv[arg], argv[arg + 1], argv[arg + 2] };
    const char *software = getenv("OPENFRAME_VULKAN_SOFTWARE");
    Compute *compute = compute_create(CAPACITY, shaders, software && strcmp(software, "1") == 0,
                                      motion || validate, motion);
    if (!compute)
        return EXIT_FAILURE;
    if (motion) {
        bool matches = check_motion_parity(compute, inject_mismatch);
        return compute_destroy(compute) && matches ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    static Buffers buffers;
    Counts counts[KERNEL_COUNT] = { 0 };
    PixelRun run = { compute, &buffers, counts, inject_mismatch };
    bool matches = check_protocol_pairs(check_pixel_pair, &run) && padded_control(compute, &buffers, counts);
    if (!compute_destroy(compute) || !matches)
        return EXIT_FAILURE;
    for (int k = 0; k < KERNEL_COUNT; ++k) {
        printf("%s: %u dispatches, %" PRIu64 " RGB bytes, %" PRIu64 " footprint words, "
               "%" PRIu64 " padding/guard words match\n",
               kernel_names[k], counts[k].dispatches, counts[k].rgb_bytes, counts[k].mask_words, counts[k].guard_words);
    }
    return EXIT_SUCCESS;
}
