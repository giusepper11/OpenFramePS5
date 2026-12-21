#ifndef PRESENT_PROFILE_H
#define PRESENT_PROFILE_H
#include "integrated.h"

/* Caller owns the source buffers, Vulkan graph and flip confirmations.
 * Start each uninterrupted stream with zeroed state and a confirmed seed.
 * Source and midpoint calls use one-based sequence numbers and microseconds. */
typedef struct {
    unsigned last, awaiting_mid, render_us, automatic;
    lab_recovery *recovery;
    lab_pacer *pacer;
} lab_profile;

static inline int lab_profile_source(lab_profile *p,unsigned id,unsigned render_us)
{
    if (!p || !p->recovery || !p->pacer || !id || p->awaiting_mid || id!=p->last+1)
        return 0;
    if (p->automatic) lab_integrated_update(p->recovery,p->pacer,id,render_us);
    p->last=id;
    p->render_us=render_us;
    p->awaiting_mid=!p->recovery->direct;
    return 1;
}

/* In Direct, publish the next input immediately after REAL. In X2,
 * schedule it relative to the confirmed MID using the returned offset. */
static inline unsigned lab_profile_mid(lab_profile *p,unsigned id,unsigned mid_us,
                                       uint64_t real_interval,uint64_t mid_interval)
{
    if (!p || !p->awaiting_mid || id!=p->last) return 0;
    p->awaiting_mid=0;
    if (!p->automatic) return 7500;
    return lab_guarded_delay(p->pacer,p->render_us,mid_us,
                             real_interval>25025 || mid_interval>25025);
}
#endif
