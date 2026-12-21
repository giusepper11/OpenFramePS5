#ifndef OPENFRAME_GENERATION_H
#define OPENFRAME_GENERATION_H

#include "interpolation.h"
#include "pacing.h"

/* Zero-initialize one instance per serialized presenter. The backend owns
 * generation resources. The caller submits work and confirms each flip. */
typedef enum {
    OF_GEN_UNSEEDED, OF_GEN_READY, OF_GEN_RECORD, OF_GEN_PENDING,
    OF_GEN_MIDPOINT, OF_GEN_REAL
} of_generation_stage;

typedef struct {
    of_interpolation graph;
    of_pacing timing;
    uint64_t session, sequence;
    of_generation_stage stage;
    unsigned confirmed, midpoints, direct;
} of_generation;

static inline int of_generation_open(of_generation *s,
                                     const of_interpolation_backend *backend, void *user)
{
    return s && of_interpolation_open(&s->graph, backend, user);
}

/* Confirm a displayed seed or restart after a cut. Retire pending GPU
 * work first. Graph counters span the open lifetime, flip counts one seed. */
static inline int of_generation_seed(of_generation *s, of_pacing_mode mode,
                                     uint64_t session, uint64_t sequence)
{
    of_pacing timing;
    if (!s || !session || sequence == UINT64_MAX || !of_pacing_reset(&timing, mode) ||
        !of_interpolation_reset(&s->graph)) return 0;
    s->timing = timing;
    s->session = session;
    s->sequence = sequence;
    s->confirmed = s->midpoints = s->direct = 0;
    s->stage = OF_GEN_READY;
    return 1;
}

static inline of_pacing_action of_generation_source(of_generation *s, uint64_t session,
                                                    uint64_t sequence, unsigned render_us)
{
    if (!s || s->stage != OF_GEN_READY || session != s->session ||
        s->sequence == UINT64_MAX || sequence != s->sequence + 1)
        return OF_PACING_INVALID;
    of_pacing_action action = of_pacing_source(&s->timing, s->confirmed + 1, render_us);
    if (action) s->stage = action == OF_PACING_X2 ? OF_GEN_RECORD : OF_GEN_REAL;
    return action;
}

/* Descriptors correspond to the last confirmed source and the next input.
 * Discard failed commands. Retry recording or reseed after recovery. */
static inline int of_generation_record(of_generation *s, void *commands,
                                       const void *previous, const void *current, const void *output)
{
    if (!s || s->stage != OF_GEN_RECORD) return 0;
    const of_interpolation_input a = {previous, s->session, s->sequence};
    const of_interpolation_input b = {current, s->session, s->sequence + 1};
    if (!of_interpolation_record(&s->graph, commands, &a, &b, output)) return 0;
    s->stage = OF_GEN_PENDING;
    return 1;
}

/* Report fence status before displaying the midpoint. Failure requires
 * a new seed and never counts as a successful presentation. */
static inline int of_generation_finish(of_generation *s, int success)
{
    if (!s || s->stage != OF_GEN_PENDING) return 0;
    int ok = of_interpolation_finish(&s->graph, success);
    s->stage = ok ? OF_GEN_MIDPOINT : OF_GEN_UNSEEDED;
    return ok;
}

/* Confirm a midpoint flip. Return the next producer offset in microseconds,
 * or zero on error. Direct starts immediately after the real flip. */
static inline unsigned of_generation_midpoint(of_generation *s, uint64_t sequence,
                                              unsigned compute_us, uint64_t real_interval,
                                              uint64_t mid_interval)
{
    if (!s || s->stage != OF_GEN_MIDPOINT || sequence != s->sequence + 1) return 0;
    unsigned delay = of_pacing_midpoint(&s->timing, s->confirmed + 1, compute_us,
                                         real_interval, mid_interval);
    if (delay) {
        ++s->midpoints;
        s->stage = OF_GEN_REAL;
    }
    return delay;
}

static inline int of_generation_real(of_generation *s, uint64_t sequence)
{
    if (!s || s->stage != OF_GEN_REAL || sequence != s->sequence + 1) return 0;
    ++s->confirmed;
    s->direct += s->timing.recovery.direct;
    s->sequence = sequence;
    s->stage = OF_GEN_READY;
    return 1;
}

static inline int of_generation_close(of_generation *s)
{
    if (!s || !of_interpolation_close(&s->graph)) return 0;
    s->stage = OF_GEN_UNSEEDED;
    return 1;
}
#endif
