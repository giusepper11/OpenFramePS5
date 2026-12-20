/* Private offscreen FSR 3.1 reconstruction. One in-flight frame per view. */
#ifndef OPENFRAME_RADV_TEMPORAL_H
#define OPENFRAME_RADV_TEMPORAL_H
#include "pass.h"

enum temporal_slot {
    COLOR, DEPTH, MOTION, REACTIVE, COMPOSITION, EXPOSURE,
    DILATED_MOTION, DILATED_DEPTH, RECONSTRUCTED, FAR_DEPTH, FAR_HALF,
    ATOMIC_LUMA, ATOMIC_CHANGE, LUMA_LAST, PYRAMID, SHADING, MASKS, LOCKS,
    INSTABILITY, OUTPUT, FRAME_INFO, LUMA, OLD_LUMA, ACCUM, OLD_ACCUM,
    HISTORY, OLD_HISTORY, INTERNAL, OLD_INTERNAL,
    MIP0, MIP1, MIP2, MIP3, MIP4, MIP5, LINEAR, CONSTANTS, SPD, SLOT_COUNT
};
enum { TEMPORAL_PASSES = 7 };

struct temporal_frame {
    float jitter[2], delta_seconds, pre_exposure, exposure;
    float near_plane, far_plane, tan_half_fov;
    int reset;
};

struct temporal_trace {
    const char *file;
    uint32_t groups[3];
    uint32_t constants[37], spd[6];
};

struct temporal {
    struct radv_context *c;
    struct barriers barriers;
    VkExtent2D render, display;
    struct radv_pass passes[TEMPORAL_PASSES];
    struct radv_resource slots[SLOT_COUNT];
    uint32_t frames;
    int borrowed_output;
    float previous_jitter[2], previous_pre_exposure;
    PFN_vkCmdClearColorImage clear;
    PFN_vkCmdCopyImage copy;
    PFN_vkCmdUpdateBuffer update;
    PFN_vkCmdBindPipeline pipeline;
    PFN_vkCmdBindDescriptorSets bind;
    PFN_vkCmdDispatch dispatch;
};

/* Inputs are linear FP32 images in GENERAL, with unjittered motion in render
 * pixels pointing to the previous frame. Clear omitted masks to zero.
 * Initialize once before upload. Commit only after the output fence signals. */
VkResult temporal_create(struct temporal *t, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                         struct barriers barriers, const struct shader *inventory, uint32_t count,
                         VkExtent2D render, VkExtent2D display);
/* The owner transitions output to GENERAL and keeps it alive through destroy.
 * Finish reading OUTPUT before reusing it. Never borrow a history image. */
VkResult temporal_create_borrowed(struct temporal *t, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                                  struct barriers barriers, const struct shader *inventory, uint32_t count,
                                  VkExtent2D render, VkExtent2D display, const struct radv_resource *output);
void temporal_destroy(struct temporal *t);
void temporal_initialize(struct temporal *t, VkCommandBuffer cmd);
/* Copy optional render-sized R32F masks in GENERAL layout before record.
 * Null images explicitly reset their respective masks to zero. */
void temporal_masks(struct temporal *t, VkCommandBuffer cmd, VkImage reactive, VkImage composition);
int temporal_record(struct temporal *t, VkCommandBuffer cmd, const struct temporal_frame *frame,
                    struct temporal_trace trace[TEMPORAL_PASSES]);
void temporal_commit(struct temporal *t, const struct temporal_frame *frame);
#endif
