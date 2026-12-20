#ifndef OPENFRAME_MOTION_VIEW_H
#define OPENFRAME_MOTION_VIEW_H

#include "hybrid.h"

static inline LocalInput fixed_view(const Image *i)
{
    return (LocalInput){(const uint8_t *)i->rgb,
        {i->width, i->height, RGB8, sizeof i->rgb[0], sizeof i->rgb}, i->time_us};
}

static inline const uint8_t *texel(LocalInput i, int x, int y)
{
    return i.data + y * i.layout.stride + CHANNELS * x;
}

GlobalCandidate global_histogram(const int histogram[511], bool compensate, int samples);
GlobalCandidate global_trial(LocalInput a, LocalInput b, Shift d);
GlobalEstimate global_view(LocalInput a, LocalInput b, bool compensate, GlobalCandidate *list);
bool sample_view(LocalInput i, int x2, int y2, uint8_t *rgb);
BlockEstimate search_view(LocalInput a, LocalInput b, int left, int top,
                          Shift seed, int radius, unsigned *support);
Decision reconstruct_view(LocalInput a, LocalInput b, int x, int y, GlobalEstimate global,
                          BlockEstimate block, uint8_t *pixel, unsigned *rescues);
#endif
