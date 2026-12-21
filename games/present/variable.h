#ifndef PRESENT_VARIABLE_H
#define PRESENT_VARIABLE_H
#include <stdint.h>

#ifdef LAB_REPLAY32
enum { RATE_PAIRS=60, RATE_WINDOWS=1, RATE_TOTAL=RATE_PAIRS };
#else
enum { RATE_PAIRS=60, RATE_WINDOWS=7, RATE_TOTAL=RATE_PAIRS*RATE_WINDOWS };
#endif

/* One-based real sequence. Only the synthetic producer knows this plan. */
static inline unsigned rate_target(unsigned id)
{
    static const unsigned rates[]={30,25,30,20,30,15,30};
    return id && id<=RATE_TOTAL?rates[(id-1)/RATE_PAIRS]:0;
}

/* Use the preceding deadline so wake-up and display jitter do not
 * accumulate. The 30 fps segments use the normal flip feedback clock. */
static inline uint64_t rate_due(unsigned next,uint64_t previous,uint64_t feedback)
{
    unsigned fps=rate_target(next);
    if (!fps) return 0;
    if (fps==30) return feedback;
    unsigned k=(next-1)%RATE_PAIRS;
    return previous+(k+1)*1001000u/fps-k*1001000u/fps;
}

/* A slow publication leaves a misleadingly long queue interval. Reset
 * feedback from observed timestamps, without reading the next rate. */
static inline int rate_reset(uint64_t previous,uint64_t current)
{
    return previous && current>previous && current-previous>=37000;
}

/* Wait one extra refresh for REAL only when two refreshes per flip fit
 * the measured source period. No knowledge of the synthetic rate plan. */
static inline int rate_space(uint64_t previous,uint64_t current)
{
    return previous && current>previous && current-previous>=58400;
}

static inline unsigned rate_ticks(unsigned interval)
{
    return interval<=25025?1:interval<=41708?2:interval<=58392?3:4;
}
#endif
