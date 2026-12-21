#ifndef OPENFRAME_PACING_H
#define OPENFRAME_PACING_H

#include <stdint.h>

/* Header-only C99 X2 scheduling for a 30 Hz source and 60 Hz output.
 * Durations and offsets are microseconds. No clock or GPU calls.
 * The following counters and timing window are implementation state. */
typedef struct {
    unsigned work[8], cursor, delay;
    unsigned margin, maximum, misses, stable;
} of_pacing_pacer;

/* Microseconds. Reserve 767 us of two refreshes for submission and jitter.
 * A late start can miss a refresh, so advance immediately and retreat slowly.
 * Keep a floor for bursts that cannot fit even with an immediate start. */
static inline unsigned of_pacing_next_delay(of_pacing_pacer *p,unsigned render,unsigned mid)
{
    unsigned peak=0;
    p->work[p->cursor++%8]=(render>=25600 || mid>=25600-render)?25600:render+mid;
    for (unsigned i=0;i<8;i++) if (p->work[i]>peak) peak=p->work[i];
    unsigned target=32600-peak;
    if (target>16000) target=16000;
    unsigned limit=p->delay?p->delay+500:7500;
    p->delay=target<limit?target:limit;
    return p->delay;
}

/* Lab 12. Feedback refers to the previous REAL and current MID flips.
 * The first MID follows a seed and has no scheduled producer offset. */
static inline unsigned of_pacing_guarded_delay(of_pacing_pacer *p,unsigned render,unsigned mid,int late)
{
    unsigned previous=p->delay;
    unsigned target=of_pacing_next_delay(p,render,mid);
    if (previous && late) {
        ++p->misses;
        p->stable=0;
        if (p->margin<1500) p->margin+=500;
        if (p->margin>1500) p->margin=1500;
        if (p->maximum<p->margin) p->maximum=p->margin;
    } else if (p->margin && ++p->stable==60) {
        p->stable=0;
        p->margin-=125;
    }
    /* Stay near the measured full RT baseline until heavy work ages out. */
    unsigned ceiling=16000;
    for (unsigned i=0;i<8;i++) if (p->work[i]>=20000) ceiling=7700;
    if (previous && late) ceiling=7500;
    ceiling=ceiling>7000+p->margin?ceiling-p->margin:7000;
    if (target>ceiling) target=ceiling;
    p->delay=target;
    return target;
}
typedef struct {
    unsigned direct,heavy,light,entries,returns,first_entry,first_return;
} of_pacing_recovery;

/* Called once per completed source, before deciding whether to render MID. */
static inline void of_pacing_update_recovery(of_pacing_recovery *r,unsigned id,unsigned us)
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

typedef enum {
    OF_PACING_INVALID = 0,
    OF_PACING_X2,
    OF_PACING_DIRECT
} of_pacing_action;

typedef enum { OF_PACING_FIXED = 1, OF_PACING_ADAPTIVE } of_pacing_mode;

/* One caller-owned instance per ordered stream. Treat fields as read-only. */
typedef struct {
    of_pacing_pacer pacer;
    of_pacing_recovery recovery;
    unsigned last, awaiting_mid, render_us;
    unsigned mode;
} of_pacing;

/* Reset after a confirmed seed, including after any discontinuity. */
static inline int of_pacing_reset(of_pacing *p, of_pacing_mode mode)
{
    const of_pacing empty = {{ {0},0,0,0,0,0,0 },{0,0,0,0,0,0,0},0,0,0,0};
    if (!p || (mode != OF_PACING_FIXED && mode != OF_PACING_ADAPTIVE)) return 0;
    *p = empty;
    p->mode = mode;
    return 1;
}

/* Submit consecutive IDs starting at 1. DIRECT skips interpolation and
 * starts the next source immediately after the confirmed source flip.
 * Invalid calls leave the stream unchanged. */
static inline of_pacing_action of_pacing_source(of_pacing *p, unsigned id, unsigned render_us)
{
    if (!p || !p->mode || !id || p->awaiting_mid || id != p->last + 1)
        return OF_PACING_INVALID;
    if (p->mode == OF_PACING_ADAPTIVE) {
        unsigned was_direct = p->recovery.direct;
        of_pacing_update_recovery(&p->recovery, id, render_us);
        if (was_direct && !p->recovery.direct) {
            of_pacing_pacer fresh = {{0},0,0,0,p->pacer.maximum,p->pacer.misses,0};
            p->pacer = fresh;
        }
    }
    p->last = id;
    p->render_us = render_us;
    p->awaiting_mid = !p->recovery.direct;
    return p->awaiting_mid ? OF_PACING_X2 : OF_PACING_DIRECT;
}

/* After an X2 midpoint flip, report its compute duration and the intervals
 * ending at the previous source and current midpoint (0 if unavailable).
 * Return the offset from this flip to the next source start, or 0 on error. */
static inline unsigned of_pacing_midpoint(of_pacing *p, unsigned id, unsigned mid_us,
                                          uint64_t real_interval, uint64_t mid_interval)
{
    if (!p || !p->awaiting_mid || id != p->last) return 0;
    p->awaiting_mid = 0;
    if (p->mode == OF_PACING_FIXED) return 7500;
    return of_pacing_guarded_delay(&p->pacer, p->render_us, mid_us,
                                   real_interval > 25025 || mid_interval > 25025);
}
#endif
