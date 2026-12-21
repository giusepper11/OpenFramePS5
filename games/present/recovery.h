#ifndef PRESENT_RECOVERY_H
#define PRESENT_RECOVERY_H
#include "lab.h"

typedef struct {
    unsigned direct,heavy,light,entries,returns,first_entry,first_return;
} lab_recovery;

/* Called once per completed source, before deciding whether to render MID. */
static inline void lab_update_recovery(lab_recovery *r,unsigned id,unsigned us)
{
    if (!r->direct) {
        r->heavy=us>=24000?r->heavy+1:0;
        if (r->heavy==2) {
            r->heavy=0;
            r->direct=1;
            if (!r->entries++) r->first_entry=id;
        }
    } else {
        r->light=us<=18000?r->light+1:0;
        if (r->light==12) {
            r->light=0;
            r->direct=0;
            if (!r->returns++) r->first_return=id;
        }
    }
}

/* Real and midpoint counts exclude the seed. Keep tags and slots continuous
 * even when a source contributes one flip instead of two. */
static inline int lab_recovery_plan(lab_session *s,unsigned real,unsigned direct,int after_mid)
{
    if (s->pending.tag || s->buffers!=3 || !s->first_tag || real>=LAB_PAIRS ||
        (after_mid && direct)) return 0;
    unsigned b=s->shown?real+1:0;
    enum lab_kind kind=!b || direct || after_mid?REAL:MID;
    s->enabled=!direct;
    s->pending=(lab_frame){s->first_tag+s->shown,(s->first_slot+s->shown)%3,
                           kind==MID?b-1:b,b,kind};
    return 1;
}
#endif
