#ifndef PRESENT_QUALITY_H
#define PRESENT_QUALITY_H
#include <stdint.h>

typedef struct {
    unsigned frames,samples,error,blend,large,edges,gradient,loss;
    unsigned moving,echo,reflected,reflection,temporal,variation,signature;
    unsigned long long squared;
} lab_quality;

typedef struct {
    uint32_t endpoint[2],truth,right,shadow;
    int previous;
    unsigned reflective;
} lab_sample;

static inline int lab_luma(uint32_t p)
{
    return (29*(p&255)+150*((p>>8)&255)+77*((p>>16)&255)+128)>>8;
}

static inline unsigned lab_abs(int x) { return (unsigned)(x<0?-x:x); }

static inline void lab_measure(lab_quality *q,lab_sample *s,uint32_t mid,uint32_t right)
{
    uint32_t a=s->endpoint[0],b=s->endpoint[1],t=s->truth;
    unsigned error=0;
    for (unsigned shift=0;shift<24;shift+=8) {
        int u=(a>>shift)&255,v=(b>>shift)&255,r=(t>>shift)&255;
        int delta=(int)((mid>>shift)&255)-r;
        error+=lab_abs(delta);
        q->squared+=(unsigned)(delta*delta);
        q->blend+=lab_abs((u+v)/2-r);
    }
    ++q->samples;
    q->signature=(q->signature^t)*16777619u;
    q->error+=error;
    q->large+=error>=96;
    int y=lab_luma(t),p=lab_luma(mid),u=lab_luma(a),v=lab_luma(b);
    int g=y-lab_luma(s->right),h=p-lab_luma(right);
    if (lab_abs(g)>=16) {
        ++q->edges;
        q->gradient+=lab_abs(g-h);
        q->loss+=2*lab_abs(h)<lab_abs(g);
    }
    if (lab_abs(u-v)>=32) {
        ++q->moving;
        q->echo+=lab_abs(p-y)>=24 && (lab_abs(p-u)<=6 || lab_abs(p-v)<=6);
    }
    unsigned reflective=lab_abs(y-lab_luma(s->shadow))>=8;
    if (reflective) {
        ++q->reflected;
        q->reflection+=error;
        if (s->reflective) {
            ++q->temporal;
            q->variation+=lab_abs(p-y-s->previous);
        }
    }
    s->reflective=reflective;
    s->previous=p-y;
}
#endif
