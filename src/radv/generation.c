#define VK_NO_PROTOTYPES
#include "generation.h"
#include <string.h>

/* Binding order follows the checked reflection digest. Each SPD kernel
 * needs twelve writable descriptors even when only six or seven are used. */
#define FI(name) "ffx_frameinterpolation" name "_pass.forward.spv"
#define LEVELS(a) a,a+1,a+2,a+3,a+4,a+5,a+6,a+7,a+8,a+9,a+10,a+11
static const struct {
    const char *name;
    unsigned display, tile, count, ids[17];
} steps[FG_KERNELS] = {
    {FI("_reconstruct_and_dilate"),0,8,6,{FG_MOTION,FG_DEPTH,FG_LAST_DEPTH,FG_MV,FG_Z,FG_CB}},
    {FI("_setup"),0,8,4,{FG_SCD,FG_DISOCCLUSION,FG_COUNTERS,FG_CB}},
    {FI("_reconstruct_previous_depth"),0,8,6,{FG_MV,FG_Z,FG_DISTORT,FG_MID_DEPTH,FG_CB,FG_LINEAR}},
    {FI("_game_motion_vector_field"),0,8,9,
        {FG_MV,FG_Z,FG_PREVIOUS,FG_CURRENT,FG_DISTORT,FG_X,FG_Y,FG_CB,FG_LINEAR}},
    {FI("_compute_game_vector_field_inpainting_pyramid"),0,64,17,
        {FG_X,FG_Y,FG_COUNTERS,LEVELS(FG_GAME_LEVEL),FG_CB,FG_SMALL}},
    {FI("_optical_flow_vector_field"),1,64,7,
        {FG_FLOW,FG_PREVIOUS,FG_CURRENT,FG_OX,FG_OY,FG_CB,FG_LINEAR}},
    {FI("_disocclusion_mask"),0,8,10,
        {FG_X,FG_Y,FG_LAST_DEPTH,FG_Z,FG_MID_DEPTH,FG_GAME,FG_DISTORT,FG_DISOCCLUSION,FG_CB,FG_LINEAR}},
    {FI(""),1,8,13,{FG_X,FG_Y,FG_OX,FG_OY,FG_PREVIOUS,FG_CURRENT,FG_DISOCCLUSION,
        FG_GAME,FG_COUNTERS,FG_RESULT,FG_MASK,FG_CB,FG_LINEAR}},
    {FI("_compute_inpainting_pyramid"),1,64,17,
        {FG_RESULT,FG_MASK,FG_COUNTERS,LEVELS(FG_COLOR_LEVEL),FG_CB,FG_LARGE}},
    {FI("_inpainting"),1,8,7,{FG_SCD,FG_COLOR,FG_CURRENT,FG_CURRENT,FG_RESULT,FG_MASK,FG_CB}}
};

void fg_destroy(struct generation *g)
{
    struct radv_context *c = g->flow.c;
    if (!c) return;
    for (unsigned i = 0; i < FG_KERNELS; ++i) radv_retire(c, g->passes+i);
    if (g->temporal.c) temporal_destroy(&g->temporal);
    for (unsigned i = FG_CURRENT; i; --i) radv_release(c, g->slots+i-1);
    flow_destroy(&g->flow);
    g->flow.c = NULL;
}

/* AMD SPD emits floor(log2(max(width,height))) levels, starting at half size. */
static unsigned levels(VkExtent2D e)
{
    unsigned n = e.width > e.height ? e.width : e.height, count = 0;
    while (n >>= 1) ++count;
    return count;
}

static VkExtent2D divide(VkExtent2D e, unsigned tile)
{
    return (VkExtent2D){(e.width+tile-1)/tile,(e.height+tile-1)/tile};
}

static VkResult allocate(struct generation *g, unsigned i)
{
    struct radv_context *c = g->flow.c;
    struct radv_resource *r = g->slots+i;
#ifdef OF_FG_EMBEDDED
    if (i == FG_RESULT || (c->borrow_inputs && (i == FG_DEPTH || i == FG_MOTION)))
        return VK_SUCCESS;
#endif
    VkFormat fmt = VK_FORMAT_R32G32B32A32_SFLOAT;
    /* Color mip views and unused one-pixel descriptors must agree with
     * the pyramid owner. The motion-vector pyramid stays full precision. */
    if (i == FG_COLOR || (i >= FG_COLOR_LEVEL && i < FG_COUNTERS))
        fmt = RADV_DISPLAY_COLOR;
    VkExtent2D size = g->render;
    if (i >= FG_COUNTERS) {
        VkDescriptorType type = i == FG_COUNTERS ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER :
            i == FG_LINEAR ? VK_DESCRIPTOR_TYPE_SAMPLER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        return radv_allocate(c, r, type, VK_FORMAT_UNDEFINED, (VkExtent3D){0},
                             i == FG_COUNTERS ? 64 : i == FG_CB ? 192 : 16);
    }
    if (i >= FG_GAME_LEVEL) {
        int color = i >= FG_COLOR_LEVEL;
        unsigned mip = i - (color ? FG_COLOR_LEVEL : FG_GAME_LEVEL);
        if (mip < levels(color ? g->display : g->render)) {
#ifdef OF_FG_EMBEDDED
            if (c->measure) return VK_SUCCESS;
#endif
            VkImageViewCreateInfo view = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = g->slots[color ? FG_COLOR : FG_GAME].image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = fmt, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT,mip,1,0,1}};
            VkImageView handle;
            VkResult result = c->CreateImageView(c->device, &view, NULL, &handle);
            if (result == VK_SUCCESS) {
                ++c->live;
                *r = (struct radv_resource){.view = handle, .format = fmt, .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
            }
            return result;
        }
        size = (VkExtent2D){1,1};
    } else if (i == FG_GAME || i == FG_COLOR) {
        size = i == FG_GAME ? g->render : g->display;
        return radv_mip_chain(c, r, (VkExtent3D){size.width/2,size.height/2,1}, fmt, levels(size));
    } else {
        if (g->combined && (i == FG_DEPTH || i == FG_MOTION)) return VK_SUCCESS;
        if (i == FG_PREVIOUS || i == FG_RESULT || i == FG_MASK) size = g->display;
        if (i == FG_DISTORT) size = (VkExtent2D){1,1};
        if (i == FG_OX || i == FG_OY) size = divide(g->display,8);
        switch (i) {
        case FG_MOTION: case FG_MV: case FG_DISTORT: case FG_DISOCCLUSION: fmt = VK_FORMAT_R32G32_SFLOAT; break;
        case FG_DEPTH: case FG_Z: case FG_MASK: fmt = VK_FORMAT_R32_SFLOAT; break;
        case FG_PREVIOUS: case FG_RESULT: fmt = RADV_DISPLAY_COLOR; break;
        default: fmt = VK_FORMAT_R32_UINT; break;
        }
    }
    return radv_allocate(c, r, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, fmt, (VkExtent3D){size.width,size.height,1}, 0);
}

VkResult fg_create(struct generation *g, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                   struct barriers barriers, const struct shader *inventory, uint32_t count, int combined)
{
    return fg_create_sized(g,c,get,barriers,inventory,count,combined,
                           (VkExtent2D){FG_RENDER,FG_RENDER},(VkExtent2D){FG_DISPLAY,FG_DISPLAY});
}

VkResult fg_create_sized(struct generation *g, struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                         struct barriers barriers, const struct shader *inventory, uint32_t count,
                         int combined, VkExtent2D render, VkExtent2D display)
{
    *g = (struct generation){.combined = combined,.render = render,.display = display};
    int full_hd = display.width == 1920 && display.height == 1080 &&
                  render.width == 960 && render.height == 540;
    if (!render.width || !render.height || (!full_hd && (render.width%8 || render.height%8)) ||
        render.width > display.width || render.height > display.height)
        return VK_ERROR_INITIALIZATION_FAILED;
    VkResult result = flow_create(&g->flow, c, get, barriers, inventory, count, display);
    if (result != VK_SUCCESS) return result;
    g->copy = (PFN_vkCmdCopyImage)get(c->device, "vkCmdCopyImage");
    if (!g->copy) { result = VK_ERROR_INITIALIZATION_FAILED; goto fail; }
    for (unsigned i = 0; i < FG_KERNELS; ++i) {
        unsigned j = 0;
        while (j < count && strcmp(inventory[j].name, steps[i].name)) ++j;
        if (j == count || inventory[j].count != steps[i].count) {
            result = VK_ERROR_INITIALIZATION_FAILED;
            goto fail;
        }
        result = radv_compile(c, inventory+j, g->passes+i);
        if (result != VK_SUCCESS) goto fail;
    }
    for (unsigned i = 0; i < FG_CURRENT; ++i) {
        result = allocate(g,i);
        if (result != VK_SUCCESS) goto fail;
    }
    if (combined) {
        /* The copy to OF_COLOR completes before prepare() clears FG_RESULT.
         * Only OF_COLOR and FG_PREVIOUS rotate between submissions. */
        result = temporal_create_borrowed(&g->temporal, c, get, barriers, inventory, count,
                                          render, display, g->slots+FG_RESULT);
        if (result != VK_SUCCESS) {
            g->temporal.c = NULL;
            goto fail;
        }
    }
    return VK_SUCCESS;
fail:
    fg_destroy(g);
    return result;
}

void fg_initialize(struct generation *g, VkCommandBuffer cmd)
{
    flow_initialize(&g->flow, cmd);
    if (g->combined) temporal_initialize(&g->temporal, cmd);
    for (unsigned i = 0; i < FG_COUNTERS; ++i) if (g->slots[i].image)
        radv_transition(g->flow.barriers, cmd, g->slots[i].image, VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT);
}

static struct radv_resource resource(struct generation *g, unsigned slot)
{
    if (slot == FG_CURRENT) return g->flow.resources[OF_COLOR];
    if (slot == FG_FLOW) return g->flow.resources[OF_FILTERED];
    if (slot == FG_SCD) return g->flow.resources[OF_SCD];
    if (g->combined && slot == FG_DEPTH) return g->temporal.slots[DEPTH];
    if (g->combined && slot == FG_MOTION) return g->temporal.slots[MOTION];
    return g->slots[slot];
}

static struct temporal_frame metadata(int reset)
{
    return (struct temporal_frame){.delta_seconds = .016f, .pre_exposure = 1, .exposure = 1,
        .near_plane = 1, .far_plane = 100, .tan_half_fov = 1, .reset = reset};
}

static void constants(const struct generation *g, const struct temporal_frame *frame, uint32_t cb[48])
{
    const unsigned w=g->render.width, h=g->render.height, x=g->display.width, y=g->display.height;
    float z = frame->far_plane/(frame->far_plane-frame->near_plane);
    float horizontal = frame->tan_half_fov*w/h;
    uint32_t dims[] = {w,h,x,y};
    float display[] = {1.f/x,1.f/y,frame->near_plane,frame->far_plane};
    float planes[] = {z,-frame->near_plane*z,horizontal,frame->tan_half_fov,1000*frame->delta_seconds,0};
    uint32_t region[] = {8,0,w,h,0,1,0,0,x,y};
    float tail[] = {0,1,horizontal,0,frame->jitter[0],frame->jitter[1],1.f/w,1.f/h};
    memcpy(cb, dims, sizeof dims);
    memcpy(cb+4, display, sizeof display);
    cb[8] = x;
    cb[9] = y;
    cb[11] = frame->reset;
    memcpy(cb+12, planes, sizeof planes);
    cb[18] = cb[19] = 1;
    memcpy(cb+20, display, 2*sizeof(float));
    memcpy(cb+22, region, sizeof region);
    memcpy(cb+36, tail, sizeof tail);
}

static void prepare(struct generation *g, VkCommandBuffer cmd, int reset, uint32_t cb[48])
{
    struct flow *f = &g->flow;
    constants(g,&g->pending_frame,cb);
    radv_dependency(f->barriers, cmd);
    f->update(cmd, g->slots[FG_CB].buffer, 0, 192, cb);
    for (unsigned i=FG_SMALL;i<=FG_LARGE;i++) {
        VkExtent2D size = i == FG_SMALL ? g->render : g->display;
        VkExtent2D tiles = divide(size,64);
        f->update(cmd,g->slots[i].buffer,0,16,(uint32_t[]){levels(size),tiles.width*tiles.height,0,0});
    }
    if (reset) f->update(cmd, g->slots[FG_COUNTERS].buffer, 0, 64, (uint32_t[16]){0});
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT,0,VK_REMAINING_MIP_LEVELS,0,1};
    for (unsigned i = FG_LAST_DEPTH; i < FG_COUNTERS; ++i) if (g->slots[i].image) {
        if (!reset && !fg_needs_clear(i)) continue;
        VkClearColorValue v = {.float32 = {i == FG_LAST_DEPTH || i == FG_MID_DEPTH ? 1.f : 0.f}};
        f->clear(cmd, g->slots[i].image, VK_IMAGE_LAYOUT_GENERAL, &v, 1, &range);
    }
}

int fg_record(struct generation *g, VkCommandBuffer cmd, uint64_t id, int reset, struct fg_trace *trace)
{
    struct temporal_frame frame = metadata(reset);
    return fg_record_frame(g,cmd,id,&frame,trace);
}

int fg_record_frame(struct generation *g, VkCommandBuffer cmd, uint64_t id,
                    const struct temporal_frame *frame, struct fg_trace *trace)
{
    if (!frame || !(frame->near_plane > 0 && frame->far_plane > frame->near_plane &&
                    frame->delta_seconds > 0 && frame->tan_half_fov > 0)) return 0;
    int reset = frame->reset || !g->last_id;
    if (!id || id <= g->last_id || g->pending_id || (!reset && id != g->last_id+1)) return 0;
    g->pending_frame = *frame;
    g->pending_frame.reset = reset;
    struct flow *f = &g->flow;
    *trace = (struct fg_trace){.current = f->resources[OF_COLOR].image,
        .previous = reset ? VK_NULL_HANDLE : g->slots[FG_PREVIOUS].image,
        .generated = reset ? VK_NULL_HANDLE : g->slots[FG_RESULT].image};
    if (g->combined) {
        struct temporal_trace upscale[TEMPORAL_PASSES];
        if (!temporal_record(&g->temporal, cmd, &g->pending_frame, upscale)) return 0;
        ++trace->upscales;
        VkImageCopy region = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
            .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .extent = {g->display.width,g->display.height,1}};
        g->copy(cmd, g->temporal.slots[OUTPUT].image, VK_IMAGE_LAYOUT_GENERAL,
                trace->current, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
    }
    prepare(g, cmd, reset, trace->constants);
    radv_profile_end(f->c, cmd, "fg.prepare", 0);
    for (unsigned i = 0; i < (reset ? 2u : FG_KERNELS); ++i) {
        struct radv_pass *p = g->passes+i;
        struct radv_resource slots[17];
        for (unsigned j = 0; j < steps[i].count; ++j) {
            slots[j] = resource(g, steps[i].ids[j]);
            if (p->shader->bindings[j].descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
                slots[j].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
                slots[j].sampled_layout = VK_IMAGE_LAYOUT_GENERAL;
            }
        }
        if (!radv_bind(f->c, p, slots, steps[i].count)) return 0;
        radv_dependency(f->barriers, cmd);
        f->pipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->pipeline);
        f->bind(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->layout, 0, 1, &p->set, 0, NULL);
        VkExtent2D grid = divide(steps[i].display ? g->display : g->render, steps[i].tile);
        f->dispatch(cmd, grid.width, grid.height, 1);
        radv_profile_end(f->c, cmd, p->shader->name, 0);
        if (g->observe) {
            radv_dependency(f->barriers, cmd);
            if (!g->observe(g->observer, cmd, i, p->shader, slots)) return 0;
        }
        trace->files[i] = p->shader->name;
        trace->groups[i] = grid.width;
        trace->groups_y[i] = grid.height;
        ++trace->passes;
        if (!i) {
            ++trace->preparations;
            if (!flow_record(f, cmd, reset)) return 0;
        }
    }
    radv_dependency(f->barriers, cmd);
    g->pending_id = id;
    g->reset = reset;
    return 1;
}

void fg_commit(struct generation *g)
{
    if (!g->pending_id) return;
    flow_commit(&g->flow, g->reset);
    if (g->combined) {
        temporal_commit(&g->temporal, &g->pending_frame);
    }
    /* Only the real endpoint becomes history. The generated image never rotates. */
    struct radv_resource swap = g->slots[FG_PREVIOUS];
    g->slots[FG_PREVIOUS] = g->flow.resources[OF_COLOR];
    g->flow.resources[OF_COLOR] = swap;
    g->last_id = g->pending_id;
    g->pending_id = 0;
}
