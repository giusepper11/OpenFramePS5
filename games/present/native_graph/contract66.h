/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_CONTRACT66_H
#define OPENFRAME_AGC_CONTRACT66_H
#include "runtime66.h"

static inline int valid66(const of66_surface *s,enum of66_layout layout)
{
    uint64_t limit=UINT64_C(1)<<48;
    int linear=layout==OF66_LINEAR_RGBA16F;
    uint64_t required=linear?3840u*2160*8:30u*17*65536;
#ifdef LAB_SDK72
    if (layout==OF_AGC_RX_FP16) required=30u*34*65536;
#endif
    return s->address && s->address<limit && s->bytes<=limit-s->address &&
        !(s->address&65535) && s->width==3840 && s->height==2160 && s->layout==layout &&
        s->pitch_bytes==(linear?3840u*8:0u) &&
        s->bytes>=required;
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
        (p->older.layout==OF_AGC_RX_FP16 || p->older.layout==OF_AGC_LINEAR_FP16) &&
        valid66(&p->older,p->older.layout) && valid66(&p->newer,p->older.layout) &&
#else
        valid66(&p->older,OF66_LINEAR_RGBA16F) && valid66(&p->newer,OF66_LINEAR_RGBA16F) &&
#endif
        valid66(&p->output,OF66_TILED_64KB_RX_PQ10) &&
        disjoint66(&p->older,&p->newer) && disjoint66(&p->older,&p->output) &&
        disjoint66(&p->newer,&p->output);
}
#endif
