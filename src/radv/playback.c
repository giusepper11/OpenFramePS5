#define VK_NO_PROTOTYPES
#include "playback.h"
#include "../fsr31_internal.h"
#include <stdlib.h>
#include <string.h>

#define FUNCTIONS(F) \
    F(GetDeviceQueue) F(CreateCommandPool) F(DestroyCommandPool) F(ResetCommandPool) \
    F(AllocateCommandBuffers) F(BeginCommandBuffer) F(EndCommandBuffer) \
    F(CreateFence) F(DestroyFence) F(ResetFences) F(GetFenceStatus) F(QueueSubmit) \
    F(MapMemory) F(UnmapMemory) F(FlushMappedMemoryRanges) F(InvalidateMappedMemoryRanges) \
    F(CmdCopyBufferToImage) F(CmdCopyImageToBuffer) F(CreateQueryPool) F(DestroyQueryPool) \
    F(CmdResetQueryPool) F(CmdWriteTimestamp) F(GetQueryPoolResults)

enum {
    RENDER = 64, DISPLAY = 128, SMALL = RENDER*RENDER*sizeof(float),
    LARGE = DISPLAY*DISPLAY*4*sizeof(float), DEPTH_OFFSET = LARGE,
    MOTION_OFFSET = DEPTH_OFFSET+SMALL, MASK_OFFSET = MOTION_OFFSET+2*SMALL,
    REAL_OFFSET = MASK_OFFSET+SMALL, GENERATED_OFFSET = REAL_OFFSET+LARGE,
    STAGING_BYTES = GENERATED_OFFSET+LARGE
};

struct playback {
    struct radv_context *radv;
    struct barriers barriers;
    struct radv_resource staging;
    struct temporal temporal;
    struct generation generation;
    struct temporal_frame metadata;
    VkQueue queue;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkFence fence;
    VkQueryPool queries;
    VkMappedMemoryRange range;
    unsigned char *mapped;
    void *real, *generated;
    uint64_t sequence, mask;
    float period;
    of_fsr_mode mode;
    int broken, registered;
#define FIELD(name) PFN_vk##name name;
    FUNCTIONS(FIELD)
#undef FIELD
    PFN_vkQueueSubmit2 submit2;
};

void playback_metrics(struct radv_context *c, uint64_t *gpu_ns, uint64_t *peak_bytes)
{
    if (gpu_ns) *gpu_ns = c->gpu_ns;
    if (peak_bytes) *peak_bytes = c->peak;
}

static int has_fg(of_fsr_mode mode)
{
    return mode == OF_FG || mode == OF_COMBINED;
}

static of_fsr_status ready(void *user, void *fence, uint64_t value)
{
    struct playback *p = user;
    if (p->broken) return OF_FAILED;
    return *(const uint64_t *)fence >= value ? OF_FSR_OK : OF_PENDING;
}

static void release(void *user)
{
    struct playback *p = user;
    VkDevice device = p->radv->device;
    if (p->queries) p->DestroyQueryPool(device, p->queries, NULL);
    if (p->fence) p->DestroyFence(device, p->fence, NULL);
    if (p->pool) p->DestroyCommandPool(device, p->pool, NULL);
    if (p->mapped) p->UnmapMemory(device, p->staging.memory);
    radv_release(p->radv, &p->staging);
    if (p->temporal.c) temporal_destroy(&p->temporal);
    if (p->generation.flow.c) fg_destroy(&p->generation);
    if (p->registered) --p->radv->clients;
    free(p);
}

static VkBufferImageCopy region(VkDeviceSize offset, uint32_t side)
{
    return (VkBufferImageCopy){.bufferOffset = offset,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent = {side,side,1}};
}

static void upload(struct playback *p, VkImage image, VkDeviceSize offset, uint32_t side)
{
    VkBufferImageCopy copy = region(offset, side);
    p->CmdCopyBufferToImage(p->cmd, p->staging.buffer, image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
}

static void download(struct playback *p, VkImage image, VkDeviceSize offset, uint32_t side)
{
    VkBufferImageCopy copy = region(offset, side);
    p->CmdCopyImageToBuffer(p->cmd, image, VK_IMAGE_LAYOUT_GENERAL, p->staging.buffer, 1, &copy);
}

static VkResult submit(struct playback *p)
{
    if (p->submit2) {
        VkCommandBufferSubmitInfo cmd = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = p->cmd, .deviceMask = 1};
        VkSubmitInfo2 batch = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .commandBufferInfoCount = 1, .pCommandBufferInfos = &cmd};
        return p->submit2(p->queue, 1, &batch, p->fence);
    }
    VkSubmitInfo batch = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1, .pCommandBuffers = &p->cmd};
    return p->QueueSubmit(p->queue, 1, &batch, p->fence);
}
static of_fsr_status validate(void *user, const of_fsr_frame *f, const of_dispatch *d)
{
    struct playback *p = user;
    unsigned side = p->mode == OF_NATIVE_AA ? RENDER : DISPLAY;
    int external = p->mode == OF_FG;
    if (f->render.width != RENDER || f->render.height != RENDER ||
        f->display.width != side || f->display.height != side ||
        f->color.format != OF_RGBA32F || f->motion.format != OF_RG32F ||
        (!external && f->real_output.format != OF_RGBA32F) ||
        (has_fg(p->mode) && f->generated_output.format != OF_RGBA32F) ||
        f->reactive.handle || f->transparency.handle || f->near_z != 1 ||
        f->far_z != 100 || f->depth_range != OF_FORWARD ||
        f->vertical_fov < 1.57079f || f->vertical_fov > 1.57080f ||
        d->scale[0] != 1 || d->scale[1] != 1 || f->meters_per_unit != 1 ||
        f->jitter[0] || f->jitter[1] || f->pre_exposure != 1 ||
        (has_fg(p->mode) && f->delta_us != 16000)) return OF_UNSUPPORTED_MODE;
    return OF_FSR_OK;
}

static of_fsr_status record(void *user, const of_fsr_frame *f, const of_dispatch *d, uint64_t *ticket)
{
    struct playback *p = user;
    VkDevice device = p->radv->device;
    unsigned side = p->mode == OF_NATIVE_AA ? RENDER : DISPLAY;
    int external = p->mode == OF_FG;
    memcpy(p->mapped, f->color.handle, external ? LARGE : 4*SMALL);
    memcpy(p->mapped+DEPTH_OFFSET, f->depth.handle, SMALL);
    memcpy(p->mapped+MOTION_OFFSET, f->motion.handle, 2*SMALL);
    memset(p->mapped+MASK_OFFSET, 0, SMALL);
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    if (p->FlushMappedMemoryRanges(device, 1, &p->range) ||
        p->ResetCommandPool(device, p->pool, 0) ||
        p->BeginCommandBuffer(p->cmd, &begin)) goto fail;
    if (!p->sequence) {
        if (has_fg(p->mode)) fg_initialize(&p->generation, p->cmd);
        else temporal_initialize(&p->temporal, p->cmd);
        radv_dependency(p->barriers, p->cmd);
    }
    struct temporal *t = p->mode == OF_COMBINED ? &p->generation.temporal : &p->temporal;
    if (external) {
        upload(p, p->generation.flow.resources[OF_COLOR].image, 0, DISPLAY);
        upload(p, p->generation.slots[FG_DEPTH].image, DEPTH_OFFSET, RENDER);
        upload(p, p->generation.slots[FG_MOTION].image, MOTION_OFFSET, RENDER);
    } else {
        upload(p, t->slots[COLOR].image, 0, RENDER);
        upload(p, t->slots[DEPTH].image, DEPTH_OFFSET, RENDER);
        upload(p, t->slots[MOTION].image, MOTION_OFFSET, RENDER);
        upload(p, t->slots[REACTIVE].image, MASK_OFFSET, RENDER);
        upload(p, t->slots[COMPOSITION].image, MASK_OFFSET, RENDER);
    }
    radv_dependency(p->barriers, p->cmd);
    if (p->queries) {
        p->CmdResetQueryPool(p->cmd, p->queries, 0, 2);
        p->CmdWriteTimestamp(p->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, p->queries, 0);
        radv_dependency(p->barriers, p->cmd);
    }
    VkImage real = VK_NULL_HANDLE, generated = VK_NULL_HANDLE;
    if (has_fg(p->mode)) {
        struct fg_trace trace;
        if (!fg_record(&p->generation, p->cmd, p->sequence+1, d->reset, &trace)) goto fail;
        if (!external) real = trace.current;
        if (d->generate) generated = trace.generated;
    } else {
        struct temporal_trace trace[TEMPORAL_PASSES];
        p->metadata = (struct temporal_frame){.delta_seconds = d->delta_ms/1000.f,
            .pre_exposure = 1, .exposure = 1, .near_plane = 1, .far_plane = 100,
            .tan_half_fov = 1, .reset = d->reset};
        if (!temporal_record(t, p->cmd, &p->metadata, trace)) goto fail;
        real = t->slots[OUTPUT].image;
    }
    if (p->queries) p->CmdWriteTimestamp(p->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, p->queries, 1);
    radv_dependency(p->barriers, p->cmd);
    if (real) download(p, real, REAL_OFFSET, side);
    if (generated) download(p, generated, GENERATED_OFFSET, side);
    VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    p->barriers.legacy(p->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                       0, 1, &host, 0, NULL, 0, NULL);
    if (p->EndCommandBuffer(p->cmd) || p->ResetFences(device, 1, &p->fence) || submit(p)) goto fail;
    p->real = real ? f->real_output.handle : NULL;
    p->generated = generated ? f->generated_output.handle : NULL;
    *ticket = ++p->sequence;
    return OF_FSR_OK;
fail:
    p->broken = 1;
    return OF_FAILED;
}

static of_fsr_status poll(void *user, uint64_t ticket)
{
    struct playback *p = user;
    VkDevice device = p->radv->device;
    if (ticket != p->sequence) return OF_FAILED;
    VkResult result = p->GetFenceStatus(device, p->fence);
    if (result == VK_NOT_READY) return OF_PENDING;
    if (result || p->InvalidateMappedMemoryRanges(device, 1, &p->range)) goto fail;
    uint64_t timestamps[2];
    p->radv->gpu_ns = 0;
    if (p->queries) {
        if (p->GetQueryPoolResults(device, p->queries, 0, 2, sizeof timestamps, timestamps,
                                   sizeof timestamps[0], VK_QUERY_RESULT_64_BIT)) goto fail;
        p->radv->gpu_ns = (uint64_t)(((timestamps[1]-timestamps[0]) & p->mask)*(double)p->period);
    }
    size_t bytes = p->mode == OF_NATIVE_AA ? 4*SMALL : LARGE;
    if (p->real) memcpy(p->real, p->mapped+REAL_OFFSET, bytes);
    if (p->generated) memcpy(p->generated, p->mapped+GENERATED_OFFSET, LARGE);
    if (has_fg(p->mode)) fg_commit(&p->generation);
    else temporal_commit(&p->temporal, &p->metadata);
    return OF_FSR_OK;
fail:
    p->broken = 1;
    return OF_FAILED;
}

of_fsr_status playback_create(struct radv_context *c, PFN_vkGetDeviceProcAddr get,
                              struct barriers barriers, const struct shader *inventory,
                              uint32_t count, uint32_t family, float period, unsigned bits,
                              const of_fsr_config *config, of_fsr_mode mode, of_fsr_context **out)
{
    if (!c || !get || !barriers.legacy || !config || !out || !inventory || !count)
        return OF_BAD_DESCRIPTOR;
    if (mode < OF_UPSCALE || mode > OF_COMBINED) return OF_UNSUPPORTED_MODE;
    if (bits > 64 || (bits && !(period > 0))) return OF_BAD_TIME;
    struct playback *p = calloc(1, sizeof *p);
    if (!p) return OF_FAILED;
    VkDevice device = c->device;
    p->radv = c;
    p->barriers = barriers;
    p->mode = mode;
    p->period = period;
    p->mask = bits == 64 ? UINT64_MAX : (UINT64_C(1)<<bits)-1;
#define LOAD(name) p->name = (PFN_vk##name)get(device, "vk" #name); if (!p->name) goto fail;
    FUNCTIONS(LOAD)
#undef LOAD
    if (barriers.modern) {
        p->submit2 = (PFN_vkQueueSubmit2)get(device, "vkQueueSubmit2");
        if (!p->submit2) p->submit2 = (PFN_vkQueueSubmit2)get(device, "vkQueueSubmit2KHR");
        if (!p->submit2) goto fail;
    }
    p->GetDeviceQueue(device, family, 0, &p->queue);
    if (!p->queue) goto fail;
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = family};
    if (p->CreateCommandPool(device, &pool, NULL, &p->pool)) goto fail;
    VkCommandBufferAllocateInfo cmd = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = p->pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    if (p->AllocateCommandBuffers(device, &cmd, &p->cmd)) goto fail;
    VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (p->CreateFence(device, &fence, NULL, &p->fence)) goto fail;
    if (bits) {
        VkQueryPoolCreateInfo info = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
        if (p->CreateQueryPool(device, &info, NULL, &p->queries)) goto fail;
    }
    if (radv_allocate(c, &p->staging, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_FORMAT_UNDEFINED,
                      (VkExtent3D){0}, STAGING_BYTES)) goto fail;
    void *mapped;
    if (p->MapMemory(device, p->staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped)) goto fail;
    p->mapped = mapped;
    p->range = (VkMappedMemoryRange){.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory = p->staging.memory, .size = VK_WHOLE_SIZE};
    unsigned side = mode == OF_NATIVE_AA ? RENDER : DISPLAY;
    VkResult result = has_fg(mode) ?
        fg_create(&p->generation, c, get, barriers, inventory, count, mode == OF_COMBINED) :
        temporal_create(&p->temporal, c, get, barriers, inventory, count,
                        (VkExtent2D){RENDER,RENDER}, (VkExtent2D){side,side});
    if (result) goto fail;
    of_backend backend = {p, OF_FSR_MODE_BIT(mode), ready, record, poll, release, validate};
    of_fsr_status status = of_create_backend(config, &backend, out);
    if (status == OF_FSR_OK) {
        p->registered = 1;
        ++c->clients;
    } else release(p);
    return status;
fail:
    release(p);
    return OF_FAILED;
}
