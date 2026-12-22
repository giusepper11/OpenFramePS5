#ifndef OPENFRAME_OPENFRAME_H
#define OPENFRAME_OPENFRAME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OF_API_VERSION 1u

typedef enum of_result {
    OF_OK = 0,
    OF_INVALID_ARGUMENT,
    OF_UNSUPPORTED_VERSION
} of_result;

/* These describe the inputs available to a future renderer. */
typedef enum of_path {
    OF_PRESENT_REAL = 0,
    OF_COLOR_ONLY,
    OF_COLOR_DEPTH,
    OF_COLOR_DEPTH_MOTION
} of_path;

/* All resources are opaque, borrowed and assumed to describe the same view.
 * Use NULL for missing optional resources. No GPU work is recorded. */
typedef struct of_frame {
    uint32_t api_version;
    uint32_t width;
    uint32_t height;
    uint64_t timestamp_us;
    const void *color;
    const void *depth;
    const void *motion_vectors;
} of_frame;

typedef struct of_plan {
    of_path path;
    uint64_t timestamp_us; /* Source time for real frames, midpoint otherwise. */
} of_plan;

/* Plan one candidate between two real frames. Pass NULL for previous on
 * startup or a camera cut. A size change also returns OF_PRESENT_REAL.
 * Otherwise times must increase. A one-microsecond gap has no representable
 * midpoint and returns OF_PRESENT_REAL. The output is unchanged on error. */
of_result of_plan_frame(const of_frame *previous, const of_frame *current,
                        of_plan *out);

/* Completed color frames belong to an explicitly cooperating renderer.
 * The source never discovers, maps or copies a surface. */
#define OF_SOURCE_VERSION 1u

typedef enum of_source_status {
    OF_SOURCE_OK = 0,
    OF_SOURCE_WARMUP,
    OF_SOURCE_PAIR,
    OF_SOURCE_PENDING,
    OF_SOURCE_BUSY,
    OF_SOURCE_INVALID,
    OF_SOURCE_UNSUPPORTED,
    OF_SOURCE_UNAVAILABLE
} of_source_status;

typedef enum of_color_format {
    OF_COLOR_RGBA8 = 1,
    OF_COLOR_BGRA8,
    OF_COLOR_RGBA16F,
    OF_COLOR_RGB10A2
} of_color_format;

typedef enum of_color_transfer {
    OF_COLOR_LINEAR = 1,
    OF_COLOR_SRGB,
    OF_COLOR_PQ
} of_color_transfer;

typedef struct of_completed_color {
    uint32_t version;
    size_t size;
    uint64_t view, id, timestamp_us;
    uint32_t width, height;
    of_color_format format;
    of_color_transfer transfer;
    uint64_t layout; /* Nonzero producer-defined layout identity. */
    const void *surface;
} of_completed_color;

typedef struct of_color_pair {
    of_completed_color previous, current;
} of_color_pair;

typedef struct of_source_config {
    uint32_t version;
    size_t size;
    uint64_t view;
    void *user;
    /* OK means producer writes are complete and visible to the consumer,
     * and a read-only lease is retained. PENDING/UNAVAILABLE retain nothing.
     * Release returns the lease only after the consumer confirms retirement.
     * Callbacks and source operations are serialized and non-reentrant. */
    of_source_status (*acquire)(void *, const of_completed_color *);
    void (*release)(void *, const of_completed_color *);
} of_source_config;

typedef struct of_frame_source of_frame_source;

/* One source per nonzero view. Initialize *out to NULL. Keep callbacks and
 * user data live until destroy. */
of_source_status of_source_create(const of_source_config *, of_frame_source **);
/* WARMUP keeps one completed real frame; PAIR returns two distinct leases.
 * All other results leave the source and output unchanged. Only PAIR writes
 * out. Changes in format/extent/layout or skipped IDs restart history.
 * A producer must not reuse the current leased surface for a new frame.
 * Call reset before a new timeline, view generation, or camera cut. */
of_source_status of_source_offer(of_frame_source *, const of_completed_color *,
                                 of_color_pair *out);
/* Only after all GPU/consumer accesses retire. keep_current=0 clears both
 * leases (e.g. failed or discarded consumer work), 1 preserves new history. */
of_source_status of_source_finish(of_frame_source *, int keep_current);
/* Reset/destroy are BUSY while a pair is outstanding; no waits are performed. */
of_source_status of_source_reset(of_frame_source *);
of_source_status of_source_destroy(of_frame_source **);


#ifdef __cplusplus
}
#endif

#endif
