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

#ifdef __cplusplus
}
#endif

#endif
