#ifndef OPENFRAME_RADV_PLAYBACK_H
#define OPENFRAME_RADV_PLAYBACK_H
#include <openframe/fsr31.h>
#include "generation.h"

/* Fixed forward-depth FP32 profile. Borrow host arrays until SDK retirement.
 * The device, queue, and shader inventory must outlive the returned context. */
of_fsr_status playback_create(struct radv_context *, PFN_vkGetDeviceProcAddr,
                              struct barriers, const struct shader *, uint32_t, uint32_t,
                              float, unsigned, const of_fsr_config *, of_fsr_mode,
                              of_fsr_context **);

/* Diagnostic metrics for the last completed job on this Vulkan device. */
void playback_metrics(struct radv_context *, uint64_t *gpu_ns, uint64_t *peak_bytes);
#endif
