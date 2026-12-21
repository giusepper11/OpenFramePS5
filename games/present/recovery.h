#ifndef PRESENT_RECOVERY_H
#define PRESENT_RECOVERY_H
#include "lab.h"

#include "../../include/openframe/pacing.h"

typedef of_pacing_recovery lab_recovery;
#define lab_update_recovery of_pacing_update_recovery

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
