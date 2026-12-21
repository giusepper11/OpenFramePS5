#ifndef PRESENT_FRACTION_H
#define PRESENT_FRACTION_H
#include "quality.h"

typedef struct {
    unsigned frames,samples,error,blend,moving,echo,covered,cover_error;
    unsigned revealed,reveal_error,signature;
} fraction_stats;

/* The synthetic panel advances 24 pixels per pair, exactly divisible
 * by every tested multiplier. Measure visibility changes since A. */
static inline unsigned panel_left(unsigned id,unsigned part,unsigned factor)
{
    return 160+24*id+24*part/factor;
}

static inline int panel(unsigned x,unsigned y,unsigned left)
{
    return y>=300 && y<780 && x>=left && x<left+192;
}

static inline void fraction_measure(fraction_stats *q,unsigned part,unsigned factor,
    uint32_t a,uint32_t b,uint32_t truth,uint32_t output,int before,int now)
{
    unsigned error=0;
    for (unsigned shift=0;shift<24;shift+=8) {
        int u=(a>>shift)&255,v=(b>>shift)&255,t=(truth>>shift)&255;
        int blend=(int)((u*(factor-part)+v*part+factor/2)/factor);
        error+=lab_abs((int)((output>>shift)&255)-t);
        q->blend+=lab_abs(blend-t);
    }
    ++q->samples;
    q->signature=(q->signature^truth)*16777619u;
    q->error+=error;
    if (before && !now) {
        ++q->revealed;
        q->reveal_error+=error;
    } else if (!before && now) {
        ++q->covered;
        q->cover_error+=error;
    }
    int u=lab_luma(a),v=lab_luma(b),p=lab_luma(output),t=lab_luma(truth);
    if (lab_abs(u-v)>=32) {
        ++q->moving;
        q->echo+=lab_abs(p-t)>=24 && (lab_abs(p-u)<=6 || lab_abs(p-v)<=6);
    }
}
#endif
