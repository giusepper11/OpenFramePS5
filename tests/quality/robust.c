#include "motion_view.h"

#include <limits.h>
#include <stdlib.h>

enum { MIN_GAP = 2, MAX_RESIDUAL = 6, MAX_DIFFERENCE = 12 };

bool rank_motion_cost(MotionCosts *costs, int cost)
{
    if (cost < costs->best) {
        costs->second = costs->best;
        costs->best = cost;
        costs->ties = 1;
        return true;
    }
    if (cost < costs->second)
        costs->second = cost;
    if (cost == costs->best)
        ++costs->ties;
    return false;
}

Confidence block_confidence(MotionCosts costs, int samples)
{
    if (costs.second - costs.best < MIN_GAP * samples)
        return AMBIGUOUS;
    return costs.best <= MAX_RESIDUAL * samples ? STRONG : WEAK;
}

/* D is the full displacement between real endpoints. Compare original
 * texels on common support. An odd D puts the midpoint on a half texel. */
BlockEstimate estimate_block(const Image *a, const Image *b, int left, int top)
{
    int x0 = left == 0 ? MARGIN : left;
    int y0 = top == 0 ? MARGIN : top;
    int x1 = left + BLOCK == WIDTH ? WIDTH - MARGIN : left + BLOCK;
    int y1 = top + BLOCK == HEIGHT ? HEIGHT - MARGIN : top + BLOCK;
    int samples = (x1 - x0) * (y1 - y0) * CHANNELS;
    BlockEstimate result = { .costs = { INT_MAX, INT_MAX, 0 } };

    for (int dy = -MOTION_RADIUS; dy <= MOTION_RADIUS; ++dy) {
        for (int dx = -MOTION_RADIUS; dx <= MOTION_RADIUS; ++dx) {
            int ax = x0 - floor_half(dx), ay = y0 - floor_half(dy);
            int cost = 0;
            for (int y = ay; y < ay + y1 - y0; ++y)
                for (int x = ax; x < ax + x1 - x0; ++x)
                    for (int c = 0; c < CHANNELS; ++c)
                        cost += abs(a->rgb[y][x][c] - b->rgb[y + dy][x + dx][c]);

            if (rank_motion_cost(&result.costs, cost))
                result.d = (Shift){ dx, dy };
        }
    }
    result.confidence = block_confidence(result.costs, samples);
    return result;
}

/* Coordinates are in half pixels. Duplicate a tap on integer axes,
 * including the last row or column, so every read stays in bounds. */
bool sample_view(LocalInput image, int x2, int y2, uint8_t *rgb)
{
    if (x2 < 0 || x2 > 2 * (image.layout.width - 1) || y2 < 0 || y2 > 2 * (image.layout.height - 1))
        return false;
    int x0 = x2 / 2, x1 = (x2 + 1) / 2;
    int y0 = y2 / 2, y1 = (y2 + 1) / 2;
    for (int c = 0; c < CHANNELS; ++c) {
        int sum = texel(image, x0, y0)[c] + texel(image, x1, y0)[c] +
                  texel(image, x0, y1)[c] + texel(image, x1, y1)[c];
        rgb[c] = (uint8_t)((sum + 2) / 4);
    }
    return true;
}

bool sample_half(const Image *image, int x2, int y2, uint8_t rgb[CHANNELS])
{
    return sample_view(fixed_view(image), x2, y2, rgb);
}

static uint8_t recover(const Image *a, const Image *b, int x, int y,
                       Shift d, Confidence confidence, uint8_t *out)
{
    uint8_t first[CHANNELS], last[CHANNELS];
    if (confidence == STRONG) {
        if (!sample_half(a, 2 * x - d.x, 2 * y - d.y, first) ||
            !sample_half(b, 2 * x + d.x, 2 * y + d.y, last))
            return FALLBACK;
        int difference = 0;
        for (int c = 0; c < CHANNELS; ++c)
            difference += abs(first[c] - last[c]);
        if (difference <= MAX_DIFFERENCE * CHANNELS) {
            for (int c = 0; c < CHANNELS; ++c)
                out[c] = (uint8_t)((first[c] + last[c]) / 2);
            return RESAMPLED;
        }
    }
    for (int c = 0; c < CHANNELS; ++c)
        out[c] = (uint8_t)((a->rgb[y][x][c] + b->rgb[y][x][c]) / 2);
    return BLENDED;
}

/* The adaptive pass validates its own storage. The extra confidence
 * buffer must not alias any of it, including the image descriptors. */
static bool separate(const uint8_t *map, const void *ptr, size_t size)
{
    uintptr_t start = (uintptr_t)map, other = (uintptr_t)ptr;
    return WIDTH * HEIGHT <= UINTPTR_MAX - start && size <= UINTPTR_MAX - other &&
           (start + WIDTH * HEIGHT <= other || other + size <= start);
}

bool predict_robust(const Image *a, const Image *b, Image *out,
                    uint8_t decisions[WIDTH * HEIGHT], uint8_t confidence[WIDTH * HEIGHT],
                    Workspace *work)
{
    if (!confidence || !separate(confidence, a, sizeof(*a)) ||
        !separate(confidence, b, sizeof(*b)) || !separate(confidence, out, sizeof(*out)) ||
        !separate(confidence, decisions, WIDTH * HEIGHT) ||
        !separate(confidence, work, sizeof(*work)) ||
        !predict_adaptive(a, b, out, decisions, work))
        return false;
    for (int top = 0; top < HEIGHT; top += BLOCK) {
        for (int left = 0; left < WIDTH; left += BLOCK) {
            BlockEstimate block = estimate_block(a, b, left, top);
            for (int y = top; y < top + BLOCK; ++y) {
                for (int x = left; x < left + BLOCK; ++x) {
                    int i = y * WIDTH + x;
                    confidence[i] = (uint8_t)block.confidence;
                    if (decisions[i] == FALLBACK)
                        decisions[i] = recover(a, b, x, y, block.d, block.confidence, out->rgb[y][x]);
                }
            }
        }
    }
    return true;
}
