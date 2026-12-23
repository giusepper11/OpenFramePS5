/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_CONTRACT66_H
#define OPENFRAME_AGC_CONTRACT66_H
#include "runtime66.h"

#ifdef LAB_SDK72
static inline int supported66(const of66_surface *s)
{
    return (s->width==1920 && s->height==1080) ||
           (s->width==2560 && s->height==1440) ||
           (s->width==3840 && s->height==2160);
}

static inline int matches66(const of66_surface *a,const of66_surface *b)
{
    return a->width==b->width && a->height==b->height &&
           (a->layout==OF_AGC_SDR8)==(b->layout==OF_AGC_SDR8);
}
#endif

static inline uint64_t capacity66(const of66_surface *s)
{
    enum of66_layout layout=s->layout;
    int linear=layout==OF66_LINEAR_RGBA16F;
#ifdef LAB_SDK72
    if (!supported66(s)) return 0;
    unsigned rows=layout==OF_AGC_RX_FP16?64:128;
#else
    if (s->width!=3840 || s->height!=2160) return 0;
    unsigned rows=128;
#endif
    return linear?s->width*s->height*8u:
        (s->width/128)*((s->height+rows-1)/rows)*65536u;
}

static inline int valid66(const of66_surface *s,enum of66_layout layout)
{
    uint64_t limit=UINT64_C(1)<<48,required=capacity66(s);
    int linear=layout==OF66_LINEAR_RGBA16F;
    return required && s->address && s->address<limit && s->bytes<=limit-s->address &&
        !(s->address&65535) && s->layout==layout &&
        s->pitch_bytes==(linear?s->width*8u:0u) && s->bytes>=required;
}
static inline int disjoint66(const of66_surface *a,const of66_surface *b)
{
    return a->address+a->bytes<=b->address || b->address+b->bytes<=a->address;
}
static inline int pair66(const of66_pair *p)
{
    return p && p->session && p->sequence!=UINT64_MAX &&
        p->older_ready && p->newer_ready && p->output_retired &&
#ifdef LAB_SDK72
        matches66(&p->older,&p->newer) && matches66(&p->older,&p->output) &&
        valid66(&p->output,p->older.layout==OF_AGC_SDR8?OF_AGC_SDR8:OF_AGC_RX_PQ10) &&
        (p->older.layout==OF_AGC_SDR8 || p->older.layout==OF_AGC_RX_FP16 || p->older.layout==OF_AGC_LINEAR_FP16) &&
        valid66(&p->older,p->older.layout) && valid66(&p->newer,p->older.layout) &&
#else
        valid66(&p->older,OF66_LINEAR_RGBA16F) && valid66(&p->newer,OF66_LINEAR_RGBA16F) &&
        valid66(&p->output,OF66_TILED_64KB_RX_PQ10) &&
#endif
        disjoint66(&p->older,&p->newer) && disjoint66(&p->older,&p->output) &&
        disjoint66(&p->newer,&p->output);
}
#endif
