#ifndef LAB_AUTO54_H
#define LAB_AUTO54_H
#include "auto53.h"

typedef lab_auto53 lab_auto54;
enum { LAB_DIRECT_RECOVERY54=90, LAB_PRIME54=6 };

static inline unsigned lab_auto54_update(lab_auto54 *p, unsigned render_us, unsigned late)
{
    return lab_pressure_update(p,render_us,late,LAB_DIRECT_RECOVERY54);
}
#endif
