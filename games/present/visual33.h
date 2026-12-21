#ifndef PRESENT_VISUAL33_H
#define PRESENT_VISUAL33_H
#include <stdint.h>

enum { V33_STILL, V33_ALL, V33_MOTION, V33_EDGE, V33_BARS, V33_MAP, V33_COUNT };
typedef struct {
    unsigned samples, error, blend, large, blend_large;
} visual33_region;
typedef struct {
    unsigned frames;
    visual33_region regions[V33_COUNT];
} visual33_stats;

static inline unsigned visual33_delta(uint32_t p,uint32_t q)
{
    unsigned sum=0;
    for (unsigned i=0;i<24;i+=8) {
        unsigned a=(p>>i)&255,b=(q>>i)&255;
        sum+=a>b?a-b:b-a;
    }
    return sum;
}

static inline void visual33_add(visual33_region *r,unsigned error,unsigned blend)
{
    r->samples++;
    r->error+=error;
    r->blend+=blend;
    r->large+=error>72;
    r->blend_large+=blend>72;
}

/* The capture has no independent midpoint at normal speed. Only
 * measure deviation from the average of nearly unchanged endpoints. */
static inline void visual33_sample(visual33_stats *s,unsigned garage,unsigned x,unsigned y,
                                  uint32_t a,uint32_t b,uint32_t mid,const uint32_t *ref)
{
    uint32_t avg=(a&b)+(((a^b)&0xfefefefeu)>>1);
    unsigned change=visual33_delta(a,b);
    if (!ref && change>9) return;
    unsigned error=visual33_delta(mid,ref?*ref:avg);
    unsigned blend=ref?visual33_delta(avg,*ref):0;
    if (ref) {
        visual33_add(s->regions+V33_ALL,error,blend);
        if (change>=96) visual33_add(s->regions+V33_MOTION,error,blend);
        if (visual33_delta(*ref,ref[1])>=96 || visual33_delta(*ref,ref[1920])>=96)
            visual33_add(s->regions+V33_EDGE,error,blend);
    } else visual33_add(s->regions+V33_STILL,error,blend);
    if (garage && x>=32 && x<240 && y>=32 && y<88)
        visual33_add(s->regions+V33_BARS,error,blend);
    if (garage && x>=32 && x<336 && y>=880 && y<1056)
        visual33_add(s->regions+V33_MAP,error,blend);
}
#endif
