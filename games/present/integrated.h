#ifndef PRESENT_INTEGRATED_H
#define PRESENT_INTEGRATED_H
#include "adaptive.h"
#include "recovery.h"

/* Direct does not submit MID work. Start a fresh timing window on return
 * and keep the cumulative event count and peak for the phase summary. */
static inline void lab_integrated_update(lab_recovery *r,lab_pacer *p,unsigned id,unsigned render)
{
    unsigned was_direct=r->direct;
    lab_update_recovery(r,id,render);
    if (was_direct && !r->direct)
        *p=(lab_pacer){.maximum=p->maximum,.misses=p->misses};
}
#endif
