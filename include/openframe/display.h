#ifndef OPENFRAME_DISPLAY_H
#define OPENFRAME_DISPLAY_H

#include <stdint.h>

/* Window-based Flow selection. Inputs are fence-inclusive elapsed times in
 * microseconds, not utilization percentages. Apply changes only at a safe
 * graph boundary, after all work has retired. Zero indicates invalid input. */
static inline unsigned of_display_flow(unsigned current, unsigned render95,
                                       unsigned midpoint95, unsigned budget_us)
{
    if ((current != 25 && current != 33 && current != 50) ||
        !render95 || !midpoint95 || budget_us <= 2000) return 0;
    uint64_t work = (uint64_t)render95 + midpoint95;
    if (work >= budget_us) return current == 50 ? 33 : 25;
    if (work <= budget_us - 2000) return current == 25 ? 33 : 50;
    return current;
}

/* Fixed 1080p SDR presentation. The sample can use every refresh or
 * every second refresh of its nominal 60 Hz output. */
static inline int of_display_supported(unsigned width, unsigned height, unsigned fps)
{
    return (fps == 30 || fps == 60) &&
           ((width == 1280 && height == 720) || (width == 1600 && height == 900) ||
            (width == 1920 && height == 1080));
}
#endif
