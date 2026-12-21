#ifndef PRESENT_DEADLINE_H
#define PRESENT_DEADLINE_H
#include <stdint.h>

/* Microseconds from the last confirmed MID to the next producer start.
 * A late flip can have a long queue wait. Check cadence before using
 * that wait as evidence that a later start is safe. */
static inline unsigned lab_deadline_offset(unsigned previous,uint64_t wait,
                                           uint64_t real_gap,uint64_t mid_gap)
{
    if (!previous) return 16000;
    if (previous<7500 || previous>20000) return 0;
    if (real_gap>25025 || mid_gap>25025 || wait<3000)
        return previous>9000?previous-1500:7500;
    if (wait>=4000) return previous<19500?previous+500:20000;
    return previous;
}
#endif
