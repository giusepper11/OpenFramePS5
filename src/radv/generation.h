/* Private synchronous forward-depth FP32 reference profile. */
#ifndef OPENFRAME_RADV_GENERATION_H
#define OPENFRAME_RADV_GENERATION_H
#include "flow.h"
#include "temporal.h"

enum { FG_KERNELS = 10, FG_RENDER = 64, FG_DISPLAY = 128 };
enum fg_slot {
    FG_PREVIOUS, FG_DEPTH, FG_MOTION, FG_LAST_DEPTH, FG_MID_DEPTH, FG_Z, FG_MV,
    FG_DISTORT, FG_DISOCCLUSION, FG_X, FG_Y, FG_OX, FG_OY, FG_RESULT, FG_MASK,
    FG_GAME, FG_COLOR, FG_GAME_LEVEL, FG_COLOR_LEVEL = FG_GAME_LEVEL+12,
    FG_COUNTERS = FG_COLOR_LEVEL+12, FG_LINEAR, FG_CB, FG_SMALL, FG_LARGE,
    FG_CURRENT, FG_FLOW, FG_SCD
};

/* These images have complete first writes in reconstruct, setup and
 * interpolation. Keep sparse, atomic and mip targets initialized. */
static inline int fg_needs_clear(unsigned slot)
{
    return slot != FG_Z && slot != FG_MV && slot != FG_DISOCCLUSION &&
           slot != FG_RESULT && slot != FG_MASK;
}

struct fg_trace {
    VkImage previous, current, generated;
    unsigned upscales, preparations, passes;
    const char *files[FG_KERNELS];
    unsigned groups[FG_KERNELS];
    unsigned groups_y[FG_KERNELS];
    uint32_t constants[48];
};

struct generation {
    VkExtent2D render, display;
    struct temporal_frame pending_frame;
    struct flow flow;
    struct temporal temporal;
    struct radv_resource slots[FG_CURRENT];
    struct radv_pass passes[FG_KERNELS];
    /* Optional diagnostic hook before a later pass overwrites a UAV. */
    int (*observe)(void *, VkCommandBuffer, unsigned, const struct shader *, const struct radv_resource *);
    void *observer;
    PFN_vkCmdCopyImage copy;
    uint64_t last_id, pending_id;
    int combined, reset;
};

/* External: upload OF_COLOR, FG_DEPTH and FG_MOTION. Combined: upload
 * temporal inputs instead. Submit one real ID at a time, starting at 1.
 * Commit after the fence. Destroy after a failed submission. */
VkResult fg_create(struct generation *g, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                   struct barriers barriers, const struct shader *inventory, uint32_t count, int combined);
void fg_initialize(struct generation *g, VkCommandBuffer cmd);
VkResult fg_create_sized(struct generation *g, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                         struct barriers barriers, const struct shader *inventory, uint32_t count,
                         int combined, VkExtent2D render, VkExtent2D display);
int fg_record_frame(struct generation *g, VkCommandBuffer cmd, uint64_t id,
                    const struct temporal_frame *frame, struct fg_trace *trace);
int fg_record(struct generation *g, VkCommandBuffer cmd, uint64_t id, int reset, struct fg_trace *trace);
void fg_commit(struct generation *g);
void fg_destroy(struct generation *g);
#endif
