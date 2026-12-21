#ifndef OPENFRAME_INTERPOLATION_H
#define OPENFRAME_INTERPOLATION_H

#include <stdint.h>

/* One serialized stream, one outstanding midpoint. The caller owns all
 * GPU objects. Resource pointers identify backend-specific descriptors.
 * Sessions are nonzero and sequence numbers are consecutive within a pair. */
typedef struct {
    const void *resource;
    uint64_t session, sequence;
} of_interpolation_input;

/* Nonzero means success. A failed open releases its own partial resources.
 * Record validates device, readiness, format, size and native aliasing.
 * Reset invalidates temporal history without destroying allocations. */
typedef struct {
    int (*open)(void *user);
    int (*record)(void *user, void *commands, const of_interpolation_input *a,
                  const of_interpolation_input *b, const void *output);
    int (*complete)(void *user);
    void (*reset)(void *user);
    void (*close)(void *user);
} of_interpolation_backend;

/* Zero initialize before first use. Do not copy a live stream. */
typedef struct {
    of_interpolation_backend backend;
    void *user;
    uint64_t session, last, pending_session, pending_last;
    uint64_t completed, seeded;
} of_interpolation;

static inline int of_interpolation_open(of_interpolation *s,
                                        const of_interpolation_backend *backend, void *user)
{
    if (!s || s->backend.open || !backend || !backend->open || !backend->record ||
        !backend->complete || !backend->reset || !backend->close || !backend->open(user))
        return 0;
    s->backend = *backend;
    s->user = user;
    return 1;
}

static inline int of_interpolation_reset(of_interpolation *s)
{
    if (!s || !s->backend.open || s->pending_session) return 0;
    s->backend.reset(s->user);
    s->session = s->last = 0;
    return 1;
}

/* Record one midpoint at phase 0.5. On failure discard the command buffer.
 * A rejected second record never disturbs the outstanding submission. */
static inline int of_interpolation_record(of_interpolation *s, void *commands,
                                          const of_interpolation_input *a,
                                          const of_interpolation_input *b, const void *output)
{
    if (!s || !s->backend.open || s->pending_session) return 0;
    if (!commands || !a || !b || !output || !a->resource || !b->resource ||
        a->resource == b->resource || output == a->resource || output == b->resource ||
        !a->session || a->session != b->session || a->sequence == UINT64_MAX ||
        b->sequence != a->sequence + 1) return 0;
    if (s->session != a->session || s->last != a->sequence)
        of_interpolation_reset(s);
    if (!s->backend.record(s->user, commands, a, b, output)) {
        of_interpolation_reset(s);
        return 0;
    }
    s->pending_session = b->session;
    s->pending_last = b->sequence;
    return 1;
}

/* Pass nonzero only after a successful fence wait. On failure ensure
 * outstanding GPU work has retired before reusing or closing the stream. */
static inline int of_interpolation_finish(of_interpolation *s, int success)
{
    if (!s || !s->pending_session) return 0;
    uint64_t session = s->pending_session, last = s->pending_last;
    s->pending_session = s->pending_last = 0;
    if (!success || !s->backend.complete(s->user)) {
        of_interpolation_reset(s);
        return 0;
    }
    if (!s->session) ++s->seeded;
    ++s->completed;
    s->session = session;
    s->last = last;
    return 1;
}

static inline int of_interpolation_close(of_interpolation *s)
{
    if (!s || !s->backend.open || s->pending_session) return 0;
    s->backend.close(s->user);
    const of_interpolation empty = {{0,0,0,0,0},0,0,0,0,0,0,0};
    *s = empty;
    return 1;
}
#endif
