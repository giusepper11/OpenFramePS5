#define VK_NO_PROTOTYPES
#include "temporal.h"
#include <string.h>

/* Sorted descriptor order is pinned by the inventory layout digest. */
static const struct {
    const char *file;
    unsigned char count, resources[14];
} schedule[TEMPORAL_PASSES] = {
    {"ffx_fsr3upscaler_prepare_inputs_pass.forward.spv", 9,
        {MOTION,DEPTH,COLOR,DILATED_MOTION,DILATED_DEPTH,RECONSTRUCTED,FAR_DEPTH,LUMA,CONSTANTS}},
    {"ffx_fsr3upscaler_luma_pyramid_pass.forward.spv", 8,
        {LUMA,FAR_DEPTH,ATOMIC_LUMA,FRAME_INFO,LUMA_LAST,FAR_HALF,CONSTANTS,SPD}},
    {"ffx_fsr3upscaler_shading_change_pyramid_pass.forward.spv", 13,
        {LUMA,OLD_LUMA,DILATED_MOTION,EXPOSURE,ATOMIC_CHANGE,MIP0,MIP1,MIP2,MIP3,MIP4,MIP5,CONSTANTS,SPD}},
    {"ffx_fsr3upscaler_shading_change_pass.forward.spv", 4,
        {PYRAMID,SHADING,CONSTANTS,LINEAR}},
    {"ffx_fsr3upscaler_prepare_reactivity_pass.forward.spv", 14,
        {RECONSTRUCTED,DILATED_MOTION,DILATED_DEPTH,REACTIVE,COMPOSITION,OLD_ACCUM,SHADING,LUMA,
         EXPOSURE,MASKS,LOCKS,ACCUM,CONSTANTS,LINEAR}},
    {"ffx_fsr3upscaler_luma_instability_pass.forward.spv", 9,
        {EXPOSURE,MASKS,DILATED_MOTION,OLD_HISTORY,LUMA,HISTORY,INSTABILITY,CONSTANTS,LINEAR}},
    {"ffx_fsr3upscaler_accumulate_pass.forward.spv", 12,
        {EXPOSURE,MASKS,DILATED_MOTION,OLD_INTERNAL,FAR_HALF,INSTABILITY,COLOR,INTERNAL,
         OUTPUT,LOCKS,CONSTANTS,LINEAR}}
};

void temporal_destroy(struct temporal *t)
{
    for (unsigned i = 0; i < TEMPORAL_PASSES; ++i) radv_retire(t->c, t->passes + i);
    if (t->borrowed_output) t->slots[OUTPUT] = (struct radv_resource){0};
    /* Single-level views borrow the pyramid allocation. */
    for (unsigned i = SLOT_COUNT; i; --i) radv_release(t->c, t->slots + i - 1);
}

static VkResult make_slot(struct temporal *t, unsigned id)
{
    VkExtent3D size = {t->render.width, t->render.height, 1};
    VkFormat format = VK_FORMAT_R32_SFLOAT;
    VkDescriptorType type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    struct radv_resource *r = &t->slots[id];
    if (id >= MIP0 && id <= MIP5) {
        VkImageViewCreateInfo view = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = t->slots[PYRAMID].image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, id - MIP0, 1, 0, 1} };
        VkImageView handle;
        VkResult result = t->c->CreateImageView(t->c->device, &view, NULL, &handle);
        if (result == VK_SUCCESS) {
            ++t->c->live;
            *r = (struct radv_resource){.view = handle, .format = view.format, .type = type};
        }
        return result;
    }
    switch (id) {
    case COLOR: case MASKS: case FRAME_INFO: case INTERNAL: case OLD_INTERNAL:
    case HISTORY: case OLD_HISTORY: format = VK_FORMAT_R32G32B32A32_SFLOAT; break;
    case OUTPUT: format = RADV_DISPLAY_COLOR; break;
    case MOTION: case DILATED_MOTION: case EXPOSURE: case LUMA_LAST: format = VK_FORMAT_R32G32_SFLOAT; break;
    case RECONSTRUCTED: case ATOMIC_LUMA: case ATOMIC_CHANGE: format = VK_FORMAT_R32_UINT; break;
    case LINEAR: type = VK_DESCRIPTOR_TYPE_SAMPLER; break;
    case CONSTANTS: case SPD: type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; break;
    default: break;
    }
    switch (id) {
    case LOCKS: case OUTPUT: case INTERNAL: case OLD_INTERNAL:
        size = (VkExtent3D){t->display.width,t->display.height,1}; break;
    case EXPOSURE: case FRAME_INFO: case ATOMIC_LUMA: case ATOMIC_CHANGE:
        size.width = size.height = 1; break;
    case LUMA_LAST:
        size.width = (size.width+63)/64;
        size.height = (size.height+63)/64;
        break;
    case FAR_HALF: case SHADING: case PYRAMID: size.width /= 2; size.height /= 2; break;
    default: break;
    }
    if (id == PYRAMID) return radv_mip_chain(t->c, r, size, VK_FORMAT_R32G32_SFLOAT, 6);
    return radv_allocate(t->c, r, type, format, size, id == CONSTANTS ? 148 : 24);
}

VkResult temporal_create(struct temporal *t, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                         struct barriers barriers, const struct shader *inventory, uint32_t count,
                         VkExtent2D render, VkExtent2D display)
{
    return temporal_create_borrowed(t,c,get,barriers,inventory,count,render,display,NULL);
}

VkResult temporal_create_borrowed(struct temporal *t, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                                  struct barriers barriers, const struct shader *inventory, uint32_t count,
                                  VkExtent2D render, VkExtent2D display, const struct radv_resource *output)
{
    *t = (struct temporal){.c = c, .barriers = barriers, .render = render, .display = display};
    if (output && (!output->memory || !output->image || !output->view ||
        output->type != VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || output->format != RADV_DISPLAY_COLOR ||
        output->extent.width != display.width || output->extent.height != display.height ||
        output->extent.depth != 1)) return VK_ERROR_INITIALIZATION_FAILED;
    /* Full HD needs partial 8x8 input and half-resolution shading groups.
     * Keep the image extents exact and round up dispatches, never the UV scale. */
    int full_hd = display.width == 1920 && display.height == 1080 &&
                  ((render.width == 960 && render.height == 540) ||
                   (render.width == display.width && render.height == display.height));
    int uhd = display.width == 3840 && display.height == 2160 &&
              render.width == 1920 && render.height == 1080;
    if (render.width < 64 || render.height < 64 ||
        (!full_hd && !uhd && (render.width % 16 || render.height % 16)) ||
        display.width < render.width || display.height < render.height ||
        display.width > 4096 || display.height > 4096) return VK_ERROR_INITIALIZATION_FAILED;
#define GET(field, name) t->field = (PFN_vk##name)get(c->device, "vk" #name); \
    if (!t->field) return VK_ERROR_INITIALIZATION_FAILED
    GET(clear, CmdClearColorImage);
    GET(copy, CmdCopyImage);
    GET(update, CmdUpdateBuffer);
    GET(pipeline, CmdBindPipeline);
    GET(bind, CmdBindDescriptorSets);
    GET(dispatch, CmdDispatch);
#undef GET
    VkResult result;
    for (unsigned i = 0; i < TEMPORAL_PASSES; ++i) {
        unsigned j = 0;
        while (j < count && strcmp(inventory[j].name, schedule[i].file)) ++j;
        if (j == count || inventory[j].count != schedule[i].count) {
            result = VK_ERROR_INITIALIZATION_FAILED;
            goto fail;
        }
        result = radv_compile(c, inventory + j, t->passes + i);
        if (result != VK_SUCCESS) goto fail;
    }
    for (unsigned i = 0; i < SLOT_COUNT; ++i) {
        if (i == OUTPUT && output) {
            t->slots[i] = *output;
            t->borrowed_output = 1;
            continue;
        }
        result = make_slot(t, i);
        if (result != VK_SUCCESS) goto fail;
    }
    return VK_SUCCESS;
fail:
    temporal_destroy(t);
    return result;
}

void temporal_initialize(struct temporal *t, VkCommandBuffer cmd)
{
    for (unsigned i = 0; i < MIP0; ++i) {
        if (i == OUTPUT && t->borrowed_output) continue;
        radv_transition(t->barriers, cmd, t->slots[i].image, VK_IMAGE_LAYOUT_UNDEFINED,
                        VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
                        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT);
    }
}

static void clear(struct temporal *t, VkCommandBuffer cmd, unsigned slot, float first)
{
    VkClearColorValue value = {.float32 = {first, 0, 0, 0}};
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT,0,VK_REMAINING_MIP_LEVELS,0,1};
    t->clear(cmd, t->slots[slot].image, VK_IMAGE_LAYOUT_GENERAL, &value, 1, &range);
}

void temporal_masks(struct temporal *t, VkCommandBuffer cmd, VkImage reactive, VkImage composition)
{
    VkImageCopy region = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                          .extent = {t->render.width,t->render.height,1}};
    VkImage masks[] = {reactive,composition};
    for (unsigned i = 0; i < 2; ++i) {
        unsigned slot = i ? COMPOSITION : REACTIVE;
        if (!masks[i]) clear(t, cmd, slot, 0);
        else t->copy(cmd, masks[i], VK_IMAGE_LAYOUT_GENERAL,
                     t->slots[slot].image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
    }
}

static void constants(struct temporal *t, const struct temporal_frame *f, uint32_t cb[37], uint32_t spd[6])
{
    uint32_t w = t->render.width, h = t->render.height, x = t->display.width, y = t->display.height;
    int reset = !t->frames || f->reset;
    float ratio = (float)x / w;
    float z = f->far_plane / (f->far_plane - f->near_plane);
    uint32_t dims[] = {w,h,w,h,x,y,x,y,w,h,x,y};
    /* The scalar tanHalfFOV in the AMD dispatch is horizontal. */
    float horizontal = f->tan_half_fov*((float)w/h);
    float values[] = {z, -f->near_plane*z, horizontal, f->tan_half_fov,
        f->jitter[0], f->jitter[1], reset ? 0 : t->previous_jitter[0], reset ? 0 : t->previous_jitter[1],
        1.f/w, 1.f/h, (float)w/x, (float)h/y, 0, 0, horizontal, 8*ratio*ratio, f->delta_seconds,
        reset ? 1 : f->pre_exposure/t->previous_pre_exposure, 1, reset ? 0.f : (float)t->frames,
        1, 1, 1, 1.f/3, -1.f/3};
    memcpy(cb, dims, sizeof dims);
    memcpy(cb+12, values, sizeof values);
    uint32_t levels = 0;
    for (unsigned n = w > h ? w : h; n > 1; n >>= 1) ++levels;
    /* Count every dispatched SPD tile, including the partial bottom row. */
    uint32_t scale[] = {levels, ((w+63)/64)*((h+63)/64), 0, 0, w, h};
    memcpy(spd, scale, sizeof scale);
}

int temporal_record(struct temporal *t, VkCommandBuffer cmd, const struct temporal_frame *f,
                    struct temporal_trace trace[TEMPORAL_PASSES])
{
    if (!(f->near_plane > 0 && f->far_plane > f->near_plane && f->tan_half_fov > 0 &&
          f->pre_exposure > 0 && f->exposure > 0 && f->delta_seconds > 0)) return 0;
    for (unsigned i = 0; i < TEMPORAL_PASSES; ++i) {
        struct radv_pass *p = t->passes + i;
        struct radv_resource bindings[14];
        for (unsigned j = 0; j < p->shader->count; ++j) {
            bindings[j] = t->slots[schedule[i].resources[j]];
            if (p->shader->bindings[j].descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
                bindings[j].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
                bindings[j].sampled_layout = VK_IMAGE_LAYOUT_GENERAL;
            }
        }
        if (!radv_bind(t->c, p, bindings, p->shader->count)) return 0;
    }
    uint32_t cb[37], spd[6];
    constants(t, f, cb, spd);
    radv_dependency(t->barriers, cmd);
    t->update(cmd, t->slots[CONSTANTS].buffer, 0, sizeof cb, cb);
    t->update(cmd, t->slots[SPD].buffer, 0, sizeof spd, spd);
    clear(t, cmd, EXPOSURE, f->exposure);
    for (unsigned i = DILATED_MOTION; i < FRAME_INFO; ++i)
        clear(t, cmd, i, i == RECONSTRUCTED ? 1.f : 0.f);
    if (!t->frames || f->reset) {
        clear(t, cmd, FRAME_INFO, -1);
        for (unsigned i = OLD_LUMA; i <= OLD_INTERNAL; i += 2) clear(t, cmd, i, 0);
    }
    for (unsigned i = LUMA; i <= INTERNAL; i += 2) clear(t, cmd, i, 0);
    radv_profile_end(t->c, cmd, "fsr.prepare", 0);
    for (unsigned i = 0; i < TEMPORAL_PASSES; ++i) {
        struct radv_pass *p = t->passes + i;
        VkExtent2D size = i == 6 ? t->display : t->render;
        unsigned tile = i == 1 || i == 2 ? 64 : i == 3 ? 16 : 8;
        unsigned x = (size.width + tile - 1)/tile, y = (size.height + tile - 1)/tile;
        radv_dependency(t->barriers, cmd);
        t->pipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->pipeline);
        t->bind(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->layout, 0, 1, &p->set, 0, NULL);
        t->dispatch(cmd, x, y, 1);
        radv_profile_end(t->c, cmd, p->shader->name, 0);
        trace[i] = (struct temporal_trace){.file = p->shader->name, .groups = {x,y,1}};
        memcpy(trace[i].constants, cb, sizeof cb);
        memcpy(trace[i].spd, spd, sizeof spd);
    }
    radv_dependency(t->barriers, cmd);
    return 1;
}

void temporal_commit(struct temporal *t, const struct temporal_frame *f)
{
    for (unsigned i = LUMA; i <= INTERNAL; i += 2) {
        struct radv_resource swap = t->slots[i];
        t->slots[i] = t->slots[i+1];
        t->slots[i+1] = swap;
    }
    t->frames = f->reset ? 1 : t->frames + 1;
    t->previous_jitter[0] = f->jitter[0];
    t->previous_jitter[1] = f->jitter[1];
    t->previous_pre_exposure = f->pre_exposure;
}
