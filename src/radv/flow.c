#define VK_NO_PROTOTYPES
#include "flow.h"
#include <string.h>

enum kernel { PREPARE, PYRAMID, HISTOGRAM, DIVERGENCE, SEARCH, FILTER, SCALE };
static const char *const files[FLOW_KERNELS] = {
    "ffx_opticalflow_prepare_luma_pass.base.spv",
    "ffx_opticalflow_compute_luminance_pyramid_pass.base.spv",
    "ffx_opticalflow_generate_scd_histogram_pass.base.spv",
    "ffx_opticalflow_compute_scd_divergence_pass.base.spv",
    "ffx_opticalflow_compute_optical_flow_advanced_pass_v5.base.spv",
    "ffx_opticalflow_filter_optical_flow_pass_v5.base.spv",
    "ffx_opticalflow_scale_optical_flow_advanced_pass_v5.base.spv"
};

static unsigned groups(unsigned n, unsigned tile)
{
    return (n + tile - 1) / tile;
}

static void schedule(struct flow *f, unsigned w, unsigned h)
{
    struct flow_step *s = f->steps;
    *s++ = (struct flow_step){PREPARE,0,{groups(w,32),groups(h,32),1},{OF_COLOR,OF_LUMA,OF_CB}};
    *s++ = (struct flow_step){PYRAMID,0,{groups(w,64),groups(h,64),1},
        {OF_LUMA,OF_LUMA+1,OF_LUMA+2,OF_LUMA+3,OF_LUMA+4,OF_LUMA+5,OF_LUMA+6}};
    *s++ = (struct flow_step){HISTOGRAM,0,{groups(w,384),16,9},{OF_LUMA,OF_HIST,OF_CB}};
    *s++ = (struct flow_step){DIVERGENCE,0,{9,1,1},{OF_HIST,OF_PREV_HIST,OF_TEMP,OF_SCD}};
    for (int i = FLOW_LEVELS-1; i >= 0; --i) {
        unsigned x = w >> i, y = h >> i, l = (unsigned)i;
        *s++ = (struct flow_step){SEARCH,l,{groups(x,16),groups(y,16),1},
            {OF_LUMA+l,OF_PREV+l,OF_RAW+l,OF_SCD,OF_CB+l}};
        /* Luma mips truncate. Vector mips round up, starting at ceil(size/8). */
        unsigned block = 8u << l;
        *s++ = (struct flow_step){FILTER,l,{groups(groups(w,block),16),groups(groups(h,block),4),1},
            {OF_RAW+l,OF_FILTERED+l}};
        if (i) *s++ = (struct flow_step){SCALE,l,{groups(groups(w,block/2),4),groups(groups(h,block/2),4),1},
            {OF_LUMA+l,OF_PREV+l,OF_FILTERED+l,OF_RAW+l-1,OF_SCD,OF_CB+l}};
    }
}

void flow_destroy(struct flow *f)
{
    for (unsigned i = 0; i < FLOW_KERNELS; ++i) radv_retire(f->c, f->passes+i);
    for (unsigned i = 0; i < OF_COUNT; ++i) radv_release(f->c, f->resources+i);
}

static VkResult allocate_slot(struct flow *f, unsigned slot, VkExtent2D size)
{
    VkFormat format = VK_FORMAT_R32_UINT;
    VkExtent3D e = {size.width,size.height,1};
    if (slot >= OF_CB)
        return radv_allocate(f->c, f->resources+slot, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                             VK_FORMAT_UNDEFINED, (VkExtent3D){0}, 32);
    if (slot == OF_COLOR) format = RADV_DISPLAY_COLOR;
    else if (slot == OF_HIST || slot == OF_PREV_HIST) {
        e = (VkExtent3D){2304,1,1};
        if (slot == OF_PREV_HIST) format = VK_FORMAT_R32_SFLOAT;
    } else if (slot == OF_TEMP || slot == OF_SCD) e = (VkExtent3D){3,1,1};
    else {
        unsigned level = (slot - OF_LUMA) % FLOW_LEVELS;
        e.width >>= level;
        e.height >>= level;
#ifdef SP_COMPACT
        /* Display-linear highlights can exceed 1.0 before the 255x luma
         * conversion. Keep the integer range above white in both histories. */
        if (slot < OF_RAW) format = VK_FORMAT_R16_UINT;
#endif
        if (slot >= OF_RAW) {
            format = VK_FORMAT_R32G32_SINT;
            e.width = groups(size.width,8u << level);
            e.height = groups(size.height,8u << level);
        }
    }
    return radv_allocate(f->c, f->resources+slot, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, format, e, 0);
}

VkResult flow_create(struct flow *f, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                     struct barriers barriers, const struct shader *inventory, uint32_t count,
                     VkExtent2D size)
{
    *f = (struct flow){.c = c, .barriers = barriers};
    int partial =
#ifdef OF_FG_EMBEDDED
                  (size.width == 1280 && size.height == 720) ||
#endif
                  (size.width == 1920 && size.height == 1080) ||
                  (size.width == 3840 && size.height == 2160);
    if (!size.width || !size.height || (!partial && (size.width % 64 || size.height % 64)) ||
        size.width > 4096 || size.height > 4096) return VK_ERROR_INITIALIZATION_FAILED;
#define GET(field, name) f->field = (PFN_vk##name)get(c->device, "vk" #name); \
    if (!f->field) return VK_ERROR_INITIALIZATION_FAILED
    GET(clear, CmdClearColorImage);
    GET(update, CmdUpdateBuffer);
    GET(pipeline, CmdBindPipeline);
    GET(bind, CmdBindDescriptorSets);
    GET(dispatch, CmdDispatch);
#undef GET
    VkResult result;
    for (unsigned i = 0; i < FLOW_KERNELS; ++i) {
        unsigned j = 0;
        while (j < count && strcmp(inventory[j].name, files[i])) ++j;
        if (j == count || inventory[j].count > 7) {
            result = VK_ERROR_INITIALIZATION_FAILED;
            goto fail;
        }
        result = radv_compile_sets(c, inventory+j, f->passes+i, i < SEARCH ? 1 : FLOW_LEVELS, f->sets[i]);
        if (result != VK_SUCCESS) goto fail;
    }
    for (unsigned i = 0; i < OF_COUNT; ++i) {
        result = allocate_slot(f, i, size);
        if (result != VK_SUCCESS) goto fail;
    }
    schedule(f, size.width, size.height);
    return VK_SUCCESS;
fail:
    flow_destroy(f);
    return result;
}

void flow_initialize(struct flow *f, VkCommandBuffer cmd)
{
    for (unsigned i = 0; i < OF_CB; ++i)
        radv_transition(f->barriers, cmd, f->resources[i].image, VK_IMAGE_LAYOUT_UNDEFINED,
                        VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
                        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT);
}

int flow_record(struct flow *f, VkCommandBuffer cmd, int reset)
{
    /* Every dispatch in the buffer needs an independent descriptor set.
     * Coarse-to-fine scaling initializes the next finer search in place. */
    for (unsigned i = 0; i < FLOW_STEPS; ++i) {
        const struct flow_step *s = f->steps+i;
        struct radv_pass pass = f->passes[s->kernel];
        pass.set = f->sets[s->kernel][s->level];
        struct radv_resource slots[7];
        for (unsigned j = 0; j < pass.shader->count; ++j) {
            slots[j] = f->resources[s->slots[j]];
            if (pass.shader->bindings[j].descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
                slots[j].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
                slots[j].sampled_layout = VK_IMAGE_LAYOUT_GENERAL;
            }
        }
        if (!radv_bind(f->c, &pass, slots, pass.shader->count)) return 0;
    }
    radv_dependency(f->barriers, cmd);
    VkClearColorValue zero = {.uint32 = {0}};
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    for (unsigned i = OF_HIST; i < OF_CB; ++i) {
        int history = i == OF_PREV_HIST || i == OF_SCD || (i >= OF_PREV && i < OF_RAW);
        /* PrepareLuma writes the entire base image before the pyramid.
         * Previous luma is still initialized on a reset. */
        if ((history || i == OF_LUMA) && !reset && f->frame) continue;
        f->clear(cmd, f->resources[i].image, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &range);
    }
    VkExtent3D e = f->resources[OF_COLOR].extent;
    for (unsigned i = 0; i < FLOW_LEVELS; ++i) {
        uint32_t cb[8] = {e.width,e.height,i,FLOW_LEVELS,reset ? 0 : f->frame,0,0,0x3f800000u};
        f->update(cmd, f->resources[OF_CB+i].buffer, 0, sizeof cb, cb);
    }
    radv_profile_end(f->c, cmd, "flow.prepare", 0);
    for (unsigned i = 0; i < FLOW_STEPS; ++i) {
        const struct flow_step *s = f->steps+i;
        const struct radv_pass *p = f->passes+s->kernel;
        radv_dependency(f->barriers, cmd);
        f->pipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->pipeline);
        f->bind(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->layout, 0, 1, &f->sets[s->kernel][s->level], 0, NULL);
        f->dispatch(cmd, s->groups[0], s->groups[1], s->groups[2]);
        radv_profile_end(f->c, cmd, p->shader->name, s->level);
    }
    radv_dependency(f->barriers, cmd);
    return 1;
}

void flow_commit(struct flow *f, int reset)
{
    for (unsigned i = 0; i < FLOW_LEVELS; ++i) {
        struct radv_resource swap = f->resources[OF_LUMA+i];
        f->resources[OF_LUMA+i] = f->resources[OF_PREV+i];
        f->resources[OF_PREV+i] = swap;
    }
    f->frame = reset ? 1 : f->frame + 1;
}
