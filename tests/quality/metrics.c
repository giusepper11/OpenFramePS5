#include "quality.h"

#include <stdlib.h>

const Region full = { 0, 0, WIDTH, HEIGHT, REGION_RECTANGLE };
const Region interior = { MARGIN, MARGIN, WIDTH - MARGIN, HEIGHT - MARGIN, REGION_RECTANGLE };
const Region overlay = { 0, 0, WIDTH, HEIGHT, REGION_HUD };
const Region ring = { 0, 0, WIDTH, HEIGHT, REGION_RING };
const Region upper = { MARGIN, MARGIN, WIDTH - MARGIN, HEIGHT / 2, REGION_RECTANGLE };
const Region lower = { MARGIN, HEIGHT / 2, WIDTH - MARGIN, HEIGHT - MARGIN, REGION_RECTANGLE };

bool score(const Image *prediction, const Image *reference, Region region, Score *out)
{
    if (prediction->width != WIDTH || prediction->height != HEIGHT ||
        reference->width != WIDTH || reference->height != HEIGHT ||
        region.x0 < 0 || region.y0 < 0 || region.x1 > WIDTH || region.y1 > HEIGHT ||
        region.x0 >= region.x1 || region.y0 >= region.y1)
        return false;

    Score result = { 0 };
    for (int y = region.y0; y < region.y1; ++y) {
        for (int x = region.x0; x < region.x1; ++x) {
            if ((region.mask == REGION_HUD && !hud_pixel(x, y)) ||
                (region.mask == REGION_RING && !ring_pixel(x, y)))
                continue;
            for (int c = 0; c < CHANNELS; ++c) {
                int delta = prediction->rgb[y][x][c] - reference->rgb[y][x][c];
                unsigned error = (unsigned)abs(delta);
                result.samples++;
                result.sae += error;
                result.sse += error * error;
                if (error > result.max_abs)
                    result.max_abs = error;
            }
        }
    }
    if (!result.samples)
        return false;
    *out = result;
    return true;
}
