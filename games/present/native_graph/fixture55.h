/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_NATIVE_GRAPH_FIXTURE55_H
#define OPENFRAME_NATIVE_GRAPH_FIXTURE55_H

#include <stdint.h>
#include "../../display_pattern.h"

enum { FIXTURE55_W = 1920, FIXTURE55_H = 1080 };

static inline uint32_t fixture55_pixel(unsigned x, unsigned y, unsigned w, unsigned h)
{
    (void)w;
    (void)h;
    const unsigned b = (17 * x + 7 * y + ((x ^ y) >> 1)) & 255;
    const unsigned g = (3 * x + 19 * y + ((x * y) >> 6)) & 255;
    const unsigned r = (11 * x + 5 * y + ((x + y) >> 2)) & 255;
    return 0xff000000u | r << 16 | g << 8 | b;
}

static inline void fixture55_fill(uint32_t *src)
{
    for (unsigned y = 0; y < FIXTURE55_H; ++y)
        for (unsigned x = 0; x < FIXTURE55_W; ++x)
            src[y * FIXTURE55_W + x] = fixture55_pixel(x, y, FIXTURE55_W, FIXTURE55_H);
}

struct fixture55_axis {
    unsigned left, right, left_weight, right_weight;
};

/* Integer half-pixel sampling with clamped edges. The weights have
 * denominator 2 * target, so interpolation and rounding are exact. */
static inline struct fixture55_axis fixture55_axis(unsigned i, unsigned source, unsigned target)
{
    const unsigned denominator = 2 * target;
    const unsigned center = (2 * i + 1) * source;
    if (center <= target)
        return (struct fixture55_axis){ 0, 0, denominator, 0 };
    const unsigned left = (center - target) / denominator;
    if (left >= source - 1)
        return (struct fixture55_axis){ source - 1, source - 1, denominator, 0 };
    const unsigned remainder = (center - target) % denominator;
    return (struct fixture55_axis){ left, left + 1, denominator - remainder, remainder };
}

typedef uint32_t (*fixture55_reader)(unsigned x, unsigned y, unsigned w, unsigned h);

static inline uint32_t fixture55_filter(fixture55_reader read, unsigned x, unsigned y,
                                       unsigned sw, unsigned sh, unsigned dw, unsigned dh)
{
    if (sw == dw && sh == dh)
        return read(x, y, sw, sh);
    const struct fixture55_axis sx = fixture55_axis(x, sw, dw);
    const struct fixture55_axis sy = fixture55_axis(y, sh, dh);
    const uint32_t a = read(sx.left, sy.left, sw, sh);
    const uint32_t b = read(sx.right, sy.left, sw, sh);
    const uint32_t c = read(sx.left, sy.right, sw, sh);
    const uint32_t d = read(sx.right, sy.right, sw, sh);
    const uint64_t weight = UINT64_C(4) * dw * dh;
    uint32_t pixel = 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned top = ((a >> shift) & 255) * sx.left_weight +
                             ((b >> shift) & 255) * sx.right_weight;
        const unsigned bottom = ((c >> shift) & 255) * sx.left_weight +
                                ((d >> shift) & 255) * sx.right_weight;
        const uint64_t sum = (uint64_t)top * sy.left_weight + (uint64_t)bottom * sy.right_weight;
        pixel |= (uint32_t)((sum + weight / 2) / weight) << shift;
    }
    return pixel;
}

static inline uint32_t fixture55_swap(uint32_t pixel)
{
    return (pixel & 0xff00ff00u) | (pixel & 255) << 16 | ((pixel >> 16) & 255);
}

static inline uint32_t fixture55_intermediate(unsigned x, unsigned y, unsigned w, unsigned h)
{
    return fixture55_swap(fixture55_filter(fixture55_pixel, x, y, FIXTURE55_W, FIXTURE55_H, w, h));
}

static inline int fixture55_compare(uint32_t actual, uint32_t expected, int tolerance)
{
    if ((actual >> 24) != (expected >> 24))
        return 0;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const int difference = (int)((actual >> shift) & 255) - (int)((expected >> shift) & 255);
        if (difference < -tolerance || difference > tolerance)
            return 0;
    }
    return 1;
}

static inline unsigned fixture55_next(unsigned i, unsigned length, unsigned step)
{
    return i + step < length || i == length - 1 ? i + step : length - 1;
}

/* Sample the full frame on a grid including every edge and compare the real
 * path byte-for-byte at each sample. Independently reconstruct both filters
 * from the CPU pattern, including the intermediate 8-bit quantization. */
static inline int fixture55_check(unsigned height, const uint32_t *linear,
                                  const uint32_t *tiled, const uint32_t *real)
{
    if (!linear || !tiled || !real || (height != 1080 && height != 1440 && height != 2160))
        return 0;
    const unsigned width = height * 16 / 9;
    const int scaled = height != FIXTURE55_H;
    for (unsigned y = 0; y < height; y = fixture55_next(y, height, 13))
        for (unsigned x = 0; x < width; x = fixture55_next(x, width, 17))
            if (!fixture55_compare(linear[y * width + x], fixture55_intermediate(x, y, width, height), scaled))
                return 0;
    for (unsigned y = 0; y < FIXTURE55_H; y = fixture55_next(y, FIXTURE55_H, 13))
        for (unsigned x = 0; x < FIXTURE55_W; x = fixture55_next(x, FIXTURE55_W, 17)) {
            const unsigned offset = display_tile(x, y, 15);
            const uint32_t expected = fixture55_filter(fixture55_intermediate, x, y,
                width, height, FIXTURE55_W, FIXTURE55_H);
            if (real[offset] != fixture55_pixel(x, y, FIXTURE55_W, FIXTURE55_H) ||
                !fixture55_compare(tiled[offset], fixture55_swap(expected), 2 * scaled))
                return 0;
        }
    return 1;
}

#endif
