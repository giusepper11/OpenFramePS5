/* Bounded source sampling for a stream alternating interpolated and real
 * flips. Keep one state per stream. All durations are in microseconds.
 * Both timestamps must come from the same monotonic clock. */
#ifndef OPENFRAME_RADV_PACING_H
#define OPENFRAME_RADV_PACING_H

#include <stdint.h>

struct radv_pacing {
    unsigned delay, ceiling;
};

/* Clamp immediately when falling back to a slower presentation path.
 * A faster path must earn the extra delay through confirmed headroom. */
static inline void radv_pacing_limit(struct radv_pacing *p, unsigned ceiling)
{
    p->ceiling=ceiling;
    if (p->delay>ceiling) p->delay=ceiling;
}

/* Feed the submission time of a midpoint relative to the preceding real
 * flip. Recover slack gradually, but return lost margin immediately. */
static inline void radv_pacing_feedback(struct radv_pacing *p,
                                       uint64_t submit, uint64_t real_flip,
                                       unsigned target, unsigned tolerance,
                                       unsigned step)
{
    if (!real_flip || submit<real_flip) return;
    uint64_t age=submit-real_flip;
    if (age>target) {
        uint64_t excess=age-target;
        p->delay=excess>=p->delay ? 0 : p->delay-(unsigned)excess;
    } else if (target-age>tolerance && p->delay<p->ceiling) {
        unsigned room=p->ceiling-p->delay;
        p->delay+=step<room ? step : room;
    }
}

static inline unsigned radv_pacing_wait(uint64_t now, uint64_t flip, unsigned delay)
{
    if (!flip || now<flip || now-flip>=delay) return 0;
    return delay-(unsigned)(now-flip);
}

#endif
