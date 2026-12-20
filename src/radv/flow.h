/* Private optical flow context. One real frame in flight per view. */
#ifndef OPENFRAME_RADV_FLOW_H
#define OPENFRAME_RADV_FLOW_H
#include "pass.h"

enum { FLOW_LEVELS = 7, FLOW_STEPS = 24, FLOW_KERNELS = 7 };
enum flow_slot {
    OF_COLOR, OF_HIST, OF_PREV_HIST, OF_TEMP, OF_SCD, OF_LUMA,
    OF_PREV = OF_LUMA + FLOW_LEVELS, OF_RAW = OF_PREV + FLOW_LEVELS,
    OF_FILTERED = OF_RAW + FLOW_LEVELS, OF_CB = OF_FILTERED + FLOW_LEVELS,
    OF_COUNT = OF_CB + FLOW_LEVELS
};

struct flow_step {
    unsigned kernel, level, groups[3], slots[7];
};

struct flow {
    struct radv_context *c;
    struct barriers barriers;
    struct radv_resource resources[OF_COUNT];
    struct radv_pass passes[FLOW_KERNELS];
    VkDescriptorSet sets[FLOW_KERNELS][FLOW_LEVELS];
    struct flow_step steps[FLOW_STEPS];
    uint32_t frame;
    PFN_vkCmdClearColorImage clear;
    PFN_vkCmdUpdateBuffer update;
    PFN_vkCmdBindPipeline pipeline;
    PFN_vkCmdBindDescriptorSets bind;
    PFN_vkCmdDispatch dispatch;
};

/* Upload RGBA32F into OF_COLOR after initialization. Read OF_FILTERED and
 * OF_SCD in GENERAL. Commit only after the submission completes. */
VkResult flow_create(struct flow *f, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                     struct barriers barriers, const struct shader *inventory, uint32_t count,
                     VkExtent2D size);
void flow_initialize(struct flow *f, VkCommandBuffer cmd);
int flow_record(struct flow *f, VkCommandBuffer cmd, int reset);
void flow_commit(struct flow *f, int reset);
void flow_destroy(struct flow *f);
#endif
