#ifndef LAB_AUTO61_H
#define LAB_AUTO61_H

#include "auto54.h"

enum { LAB_SATURATION61_US=30500, LAB_PRIME61_OFFSET_US=27000 };

typedef struct {
    unsigned previous_saturated;
} lab_auto61;

static inline int lab_saturated61(unsigned render_us)
{
    return render_us>=LAB_SATURATION61_US;
}

static inline unsigned lab_auto61_update(lab_auto61 *guard,lab_auto54 *p,
                                         unsigned render_us,unsigned late)
{
    unsigned saturated=lab_saturated61(render_us);
    unsigned sustained=saturated && guard->previous_saturated;
    guard->previous_saturated=saturated;
    if (p->level<3 && sustained) {
        *p=(lab_auto54){0};
        p->level=3;
        return 0;
    }
    return lab_auto54_update(p,render_us,late);
}

/* The previous real flip supplies the clock. Prime near saturation only
 * after finishing the current real conversion and releasing the old input. */
static inline unsigned lab_prime61_offset(unsigned render_us,unsigned stable_pairs)
{
    if (lab_saturated61(render_us)) return LAB_PRIME61_OFFSET_US;
    if (stable_pairs>=LAB_DIRECT_RECOVERY54-LAB_PRIME54) return 7000;
    return 0;
}

#endif
