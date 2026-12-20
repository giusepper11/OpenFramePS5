#include "quality.h"

#include <stdlib.h>
#include <string.h>

/* Positive d traces the midpoint back to p-d in A and forward to p+d in B. */
static Shift search(const Image *a, const Image *b)
{
    Shift best = { 0, 0 };
    uint64_t minimum = UINT64_MAX;
    for (int dy = -MARGIN; dy <= MARGIN; ++dy) {
        for (int dx = -MARGIN; dx <= MARGIN; ++dx) {
            uint64_t cost = 0;
            for (int y = MARGIN; y < HEIGHT - MARGIN; ++y) {
                for (int x = MARGIN; x < WIDTH - MARGIN; ++x) {
                    for (int c = 0; c < CHANNELS; ++c) {
                        int delta = a->rgb[y-dy][x-dx][c] - b->rgb[y+dy][x+dx][c];
                        cost += (unsigned)abs(delta);
                    }
                }
            }
            /* Traversal order resolves remaining ties by y, then x. */
            if (cost < minimum || (cost == minimum &&
                dx * dx + dy * dy < best.x * best.x + best.y * best.y)) {
                minimum = cost;
                best.x = dx;
                best.y = dy;
            }
        }
    }
    return best;
}

static int clamp(int value, int extent)
{
    if (value < 0)
        return 0;
    return value < extent ? value : extent - 1;
}

Shift predict(Method method, const Image *a, const Image *b, Image *out)
{
    Shift d = { 0, 0 };
    out->width = WIDTH;
    out->height = HEIGHT;
    out->time_us = a->time_us + (b->time_us - a->time_us) / 2;
    if (method == REPEAT) {
        memcpy(out->rgb, a->rgb, sizeof(out->rgb));
        return d;
    }
    if (method == MOTION)
        d = search(a, b);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            const uint8_t *p = a->rgb[clamp(y-d.y, HEIGHT)][clamp(x-d.x, WIDTH)];
            const uint8_t *q = b->rgb[clamp(y+d.y, HEIGHT)][clamp(x+d.x, WIDTH)];
            for (int c = 0; c < CHANNELS; ++c)
                out->rgb[y][x][c] = (uint8_t)(((unsigned)p[c] + q[c]) / 2);
        }
    }
    return d;
}
