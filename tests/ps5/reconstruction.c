#define VK_NO_PROTOTYPES
#include "readback.h"
#include "fg-metrics.h"
#include <string.h>

#ifdef OPENFRAME_VIDEO
void video_start(void);
void video_frame(unsigned, unsigned, const float *, const float *);
void video_original(const float *);
void video_before_submit(void);
int video_pending(void);
void video_drain(int);
#define BEFORE_SUBMIT() video_before_submit()
#define AFTER_SUBMIT() video_drain(video_pending() && GetFenceStatus(device,fence)==VK_NOT_READY)
#else
#define BEFORE_SUBMIT() ((void)0)
#define AFTER_SUBMIT() ((void)0)
#endif

enum { N = 64, AREA = N*N, INPUT = AREA*9, BUFFER_BYTES = (INPUT + 128*128*4)*4 };

static void scene(float *data, unsigned frame)
{
    int pan = frame == 2 ? 2 : 0;
    for (unsigned y = 0; y < N; ++y) for (unsigned x = 0; x < N; ++x) {
        unsigned i = y*N+x;
        unsigned u = x + pan;
        int object = u >= 16 + 4*frame && u < 32 + 4*frame && y >= 16 && y < 48;
        float luma = u == 17 ? 1.f : (((u>>3) ^ (y>>3)) & 1) ? .6f : .2f;
        data[4*i] = object ? .9f : luma;
        data[4*i+1] = object ? .25f : luma;
        data[4*i+2] = object ? .125f : luma;
        data[4*i+3] = 1;
        data[4*AREA+i] = object ? .25f : .75f;
        data[5*AREA+2*i] = pan - (object && frame ? 4.f : 0.f);
        data[5*AREA+2*i+1] = 0;
        data[7*AREA+i] = data[8*AREA+i] = 0;
    }
}

static int output(probe_report *report, const float *pixels, unsigned side)
{
    float low = pixels[0], high = pixels[0];
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < side*side*4; ++i) {
        float v = pixels[i];
        if (!(v >= -65504 && v <= 65504)) return 0;
        if (!(i%4)) {
            if (v < low) low = v;
            if (v > high) high = v;
        }
        uint32_t word;
        memcpy(&word, pixels+i, sizeof word);
        hash = (hash ^ word) * 16777619u;
    }
    unsigned index = report->temporal_frames;
    if (high-low < .2f || (index%4 && hash == report->hashes[index-1])) return 0;
    if (!probe_output(index, pixels, side)) return 0;
    report->hashes[index] = hash;
    ++report->temporal_frames;
    return 1;
}

enum { FLOW_SIDE = 128, FLOW_BLOCKS = 16*16, FLOW_OFFSET = FLOW_SIDE*FLOW_SIDE*16,
       SCD_OFFSET = FLOW_OFFSET + FLOW_BLOCKS*8, HIST_OFFSET = SCD_OFFSET+16 };

static int check_schedule(const struct flow *flow, const struct flow_reference *expected, probe_report *r)
{
    for (unsigned i = 0; i < FLOW_STEPS; ++i) {
        const struct flow_step *s = flow->steps+i;
        const struct shader *shader = flow->passes[s->kernel].shader;
        const struct flow_reference *ref = expected+i;
        r->shader = shader->name;
        if (strcmp(shader->name, ref->file) || s->level != ref->level ||
            memcmp(s->groups, ref->groups, sizeof ref->groups) || shader->count != ref->count) return 0;
        for (unsigned j = 0; j < ref->count; ++j) {
            const struct flow_binding *b = ref->bindings+j;
            const struct radv_resource *resource = &flow->resources[s->slots[j]];
            if (s->slots[j] != b->slot || shader->bindings[j].binding != b->binding ||
                shader->bindings[j].descriptorType != b->type || resource->format != b->format ||
                resource->extent.width != b->width || resource->extent.height != b->height ||
                (b->type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER && resource->size != 32)) return 0;
            ++r->flow_bindings;
        }
    }
    return 1;
}

static void flow_scene(float *pixels, unsigned frame)
{
    unsigned shift = frame == 6 || frame == 11 ? 4 : 0;
    for (unsigned y = 0; y < FLOW_SIDE; ++y) for (unsigned x = 0; x < FLOW_SIDE; ++x) {
        unsigned u = (x + FLOW_SIDE - shift) % FLOW_SIDE;
        float luma = ((u*37 + y*19 + u*y*3) % 96 + (frame >= 7 ? 144 : 8)) / 256.f;
        unsigned offset = 4*(y*FLOW_SIDE+x);
        pixels[offset] = pixels[offset+1] = pixels[offset+2] = luma;
        pixels[offset+3] = 1;
    }
}

/* Nine 42x42 tiles. The histogram shader reads two extra columns
 * per tile, so keep columns 0 and 1 dark even in the adjacent tile. */
static void threshold_scene(float *data, unsigned bright)
{
    for (unsigned y = 0; y < FLOW_SIDE; ++y) for (unsigned x = 0; x < FLOW_SIDE; ++x) {
        unsigned column = x%42;
        int high = column >= 2 && (y%42)*40 + column-2 < bright;
        float v = (high ? 181.f : 41.f)/256.f;
        unsigned i = (y*FLOW_SIDE+x)*4;
        data[i] = data[i+1] = data[i+2] = v;
        data[i+3] = 1;
    }
}

static int flow_output(probe_report *r, const void *mapped, unsigned frame)
{
    const unsigned char *bytes = mapped;
    const int32_t *vectors = (const int32_t *)(bytes + FLOW_OFFSET);
    const uint32_t *scd = (const uint32_t *)(bytes + SCD_OFFSET);
    struct flow_sample *sample = r->flow + frame;
    float score;
    memcpy(&score, scd, sizeof score);
    if (!(score >= 0 && score <= 1) || scd[2]) return 0;
    sample->score_millionths = (unsigned)(score*1000000 + .5f);
    sample->history = scd[1];
    for (unsigned i = 0; i < FLOW_BLOCKS; ++i) {
        int32_t x = vectors[2*i], y = vectors[2*i+1];
        if (x || y) ++sample->moving;
        if (x == -4 && y == 0) ++sample->match;
    }
    ++r->flow_frames;
    r->flow_passes += FLOW_STEPS;
    unsigned previous = frame ? r->flow[frame-1].history : 0;
    if (scd[1] != ((previous << 1) | (unsigned)(score > .45f))) return 0;
    if ((frame <= 5 || (scd[1] & 15)) && sample->moving) return 0;
    /* The pinned SAD reduction only combines 32- or 64-lane waves.
     * Smaller software subgroups exercise recording and readback only. */
    if (r->subgroup_size != 32 && r->subgroup_size != 64) return 1;
    if (frame && (scd[1] & 1) != (frame == 7)) return 0;
    if (frame == 6 || frame == 11) return sample->match > FLOW_BLOCKS/2;
    return 1;
}

enum { RGBA_WORDS = FG_DISPLAY*FG_DISPLAY*4, FG_BYTES = 3*RGBA_WORDS*4+64 };

/* Snapshot every writable FI binding before it can be reused. */
enum { CAPTURE_BYTES = 2*1024*1024, CONTROL_WORDS = FLOW_FRAMES*(2*FLOW_BLOCKS+3) };
struct snapshot {
    unsigned meta[9], offset;
};
struct capture {
    PFN_vkCmdCopyImageToBuffer image;
    PFN_vkCmdCopyBuffer buffer;
    VkBuffer staging;
    struct generation *g;
    unsigned mode, id, reset, used, count;
    struct snapshot items[64];
};

static int save(struct capture *a, VkCommandBuffer cmd, unsigned pass, unsigned binding,
                const struct radv_resource *r, unsigned kind)
{
    unsigned w = r->extent.width, h = r->extent.height, channels = 1, level = 0;
    VkImage image = r->image;
    if (r->buffer) {
        if (r->size != 64) return 0;
        w = 16;
        h = 1;
    } else {
        if (!image) {
            if ((pass != 4 && pass != 8) || binding < 33 || binding > 44) return 0;
            level = binding-33;
            const struct radv_resource *chain = a->g->slots+(pass == 4 ? FG_GAME : FG_COLOR);
            image = chain->image;
            w = chain->extent.width >> level;
            h = chain->extent.height >> level;
        }
        switch (r->format) {
        case VK_FORMAT_R32G32B32A32_SFLOAT: channels = 4; break;
        case VK_FORMAT_R32G32_SFLOAT: case VK_FORMAT_R32G32_SINT: channels = 2; break;
        case VK_FORMAT_R32_SFLOAT: case VK_FORMAT_R32_UINT: break;
        default: return 0;
        }
    }
    unsigned bytes = w*h*channels*4;
    unsigned offset = (a->used+15u)&~15u;
    if (!w || !h || a->count >= 64 || offset+bytes > CAPTURE_BYTES) return 0;
    a->items[a->count++] = (struct snapshot){{a->mode,a->id,a->reset,pass,binding,w,h,channels,kind},offset};
    a->used = offset+bytes;
    if (r->buffer) {
        VkBufferCopy copy = {0,offset,bytes};
        a->buffer(cmd, r->buffer, a->staging, 1, &copy);
    } else {
        VkBufferImageCopy copy = {.bufferOffset = offset,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,level,0,1}, .imageExtent = {w,h,1}};
        a->image(cmd, image, VK_IMAGE_LAYOUT_GENERAL, a->staging, 1, &copy);
    }
    return 1;
}

static int observe(void *user, VkCommandBuffer cmd, unsigned pass, const struct shader *shader,
                   const struct radv_resource *slots)
{
    struct capture *a = user;
    if (pass == 1) {
        const struct radv_resource *flow = a->g->flow.resources;
        if (!save(a, cmd, pass, 0, flow+OF_FILTERED, 3) || !save(a, cmd, pass, 1, flow+OF_SCD, 4)) return 0;
    }
    for (unsigned i = 0; i < shader->count; ++i) {
        const struct radv_resource *r = slots+i;
        if (r->type != VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && r->type != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) continue;
        unsigned b = shader->bindings[i].binding;
        unsigned kind = r->buffer || r->format == VK_FORMAT_R32_UINT ? 0 :
                        (pass == 7 || pass == 9) && b == 32 ? 2 : 1;
        if (!save(a, cmd, pass, b, r, kind)) return 0;
    }
    return 1;
}

static int compare_snapshots(struct capture *a, struct fg_sample *s, const void *mapped,
                             const uint32_t **cursor, size_t *remaining)
{
    for (unsigned i = 0; i < a->count; ++i) {
        const struct snapshot *item = a->items+i;
        const unsigned *m = item->meta;
        unsigned pixels = m[5]*m[6], words = pixels*m[7];
        if (*remaining < 9+words || memcmp(*cursor, m, sizeof item->meta)) return 0;
        const uint32_t *ref = *cursor+9;
        const uint32_t *actual = (const uint32_t *)((const unsigned char *)mapped+item->offset);
        *cursor += 9+words;
        *remaining -= 9+words;
        ++s->records;
        if (m[8] == 3) compare_vectors(&s->flow, actual, ref, pixels);
        if (m[8] == 4) compare_scene(&s->flow, actual, ref);
        struct pixel_error e;
        compare_binding(&e, actual, ref, pixels, m[7], m[8]);
        if (e.failed_pixels) {
            ++s->failed;
            probe_difference(m[0], m[1], m[3], m[4], e.failed_pixels, e.worst_component, e.maximum,
                             actual[e.worst_component], ref[e.worst_component]);
        }
        if (m[3] == 9 && m[8] == 2) {
            s->final_pixels += pixels;
            s->bad_pixels += e.failed_pixels;
            if (e.maximum > s->maximum) s->maximum = e.maximum;
            s->sum += e.sum;
        }
    }
    return 1;
}

static int check_fg(const struct fg_trace *trace, const struct fg_reference *expected,
                    VkImage previous, unsigned mode, struct fg_sample *sample)
{
    unsigned passes = previous ? FG_KERNELS : 2;
    if (trace->previous != previous || !trace->current || trace->current == previous ||
        !!trace->generated != !!previous || (previous && (trace->generated == previous ||
        trace->generated == trace->current)) || trace->upscales != mode ||
        trace->preparations != 1 || trace->passes != passes) return 0;
    if (previous) expected += 2;
    for (unsigned i = 0; i < passes; ++i) {
        if (strcmp(trace->files[i], expected[i].file) || trace->groups[i] != expected[i].groups ||
            memcmp(trace->constants, expected[i].constants, sizeof trace->constants)) return 0;
    }
    sample->passes += passes;
    sample->upscales += trace->upscales;
    sample->preparations += trace->preparations;
    return 1;
}

static int check_generated(struct fg_sample *sample, const float *pixels)
{
    unsigned different[2] = {0};
    uint32_t hash = 2166136261u;
    float low = pixels[0], high = pixels[0];
    for (unsigned i = 0; i < RGBA_WORDS; ++i) {
        if (i%4 == 3) continue; /* Padding in the portable RGB UAV. */
        float v = pixels[i];
        if (!(v >= -65504 && v <= 65504)) return 0;
        if (v < low) low = v;
        if (v > high) high = v;
        for (unsigned j = 0; j < 2; ++j) {
            float endpoint = pixels[(j+1)*RGBA_WORDS+i];
            if (!(endpoint >= -65504 && endpoint <= 65504)) return 0;
            if (v-endpoint > .0001f || endpoint-v > .0001f) ++different[j];
        }
        uint32_t word;
        memcpy(&word, pixels+i, sizeof word);
        hash = (hash ^ word)*16777619u;
    }
    if (high-low < .2f || !different[0] || !different[1] || sample->generated >= 2 ||
        (sample->generated && sample->hashes[0] == hash)) return 0;
    sample->hashes[sample->generated++] = hash;
    return 1;
}

#define LOAD(name) PFN_vk##name name = (PFN_vk##name)get(device, "vk" #name); \
    if (!name) { report->stage = "missing vk" #name; return 0; }
#define TRY(call) do { report->stage = #call; report->result = (call); \
    if (report->result != VK_SUCCESS) goto cleanup; } while (0)

int probe_temporal(PFN_vkGetDeviceProcAddr get, struct radv_context *c,
                   const struct shader *inventory, uint32_t count,
                   const struct temporal_trace *oracle, const struct flow_reference *expected,
                   const struct fg_reference *fg_expected, probe_report *report)
{
    VkDevice device = c->device;
    LOAD(MapMemory)
    LOAD(UnmapMemory)
    LOAD(FlushMappedMemoryRanges)
    LOAD(InvalidateMappedMemoryRanges)
    LOAD(CreateCommandPool)
    LOAD(DestroyCommandPool)
    LOAD(ResetCommandPool)
    LOAD(AllocateCommandBuffers)
    LOAD(BeginCommandBuffer)
    LOAD(EndCommandBuffer)
    LOAD(CmdCopyBuffer)
    LOAD(CmdCopyBufferToImage)
    LOAD(CmdCopyImageToBuffer)
    LOAD(GetDeviceQueue)
    LOAD(CreateFence)
    LOAD(DestroyFence)
    LOAD(ResetFences)
#ifdef OPENFRAME_VIDEO
    LOAD(GetFenceStatus)
#endif
    LOAD(WaitForFences)
    LOAD(DeviceWaitIdle)
    LOAD(CmdPipelineBarrier)
    LOAD(QueueSubmit)
    struct barriers barriers = {.legacy = CmdPipelineBarrier};
    PFN_vkQueueSubmit2 submit = NULL;
    if (report->sync != PROBE_LEGACY) {
        int khr = report->sync == PROBE_KHR;
        barriers.modern = (PFN_vkCmdPipelineBarrier2)get(device, khr ? "vkCmdPipelineBarrier2KHR" : "vkCmdPipelineBarrier2");
        submit = (PFN_vkQueueSubmit2)get(device, khr ? "vkQueueSubmit2KHR" : "vkQueueSubmit2");
        if (!barriers.modern || !submit) return 0;
    }
    VkCommandPool pool = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    struct radv_resource staging = {0};
    struct temporal t = {0};
    struct flow flow = {0};
    struct generation g = {0};
    void *mapped = NULL;
    int ok = 0, pending = 0;
    VkQueue queue;
    GetDeviceQueue(device, report->queue_family, 0, &queue);
    VkCommandPoolCreateInfo pool_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = report->queue_family};
    TRY(CreateCommandPool(device, &pool_info, NULL, &pool));
    VkCommandBufferAllocateInfo cmd_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBuffer cmd;
    TRY(AllocateCommandBuffers(device, &cmd_info, &cmd));
    VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    TRY(CreateFence(device, &fi, NULL, &fence));
    TRY(radv_allocate(c, &staging, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_FORMAT_UNDEFINED,
                      (VkExtent3D){0}, BUFFER_BYTES));
    TRY(MapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    VkMappedMemoryRange range = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory = staging.memory, .size = VK_WHOLE_SIZE};
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
#define BEGIN_FRAME() do { \
    TRY(ResetCommandPool(device, pool, 0)); \
    TRY(BeginCommandBuffer(cmd, &begin)); \
} while (0)
#define SUBMIT_FRAME() do { \
    probe_host_visibility(barriers, cmd); \
    TRY(EndCommandBuffer(cmd)); \
    TRY(ResetFences(device, 1, &fence)); \
    BEFORE_SUBMIT(); \
    if (submit) { \
        VkCommandBufferSubmitInfo command = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, \
            .commandBuffer = cmd, .deviceMask = 1}; \
        VkSubmitInfo2 batch = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, \
            .commandBufferInfoCount = 1, .pCommandBufferInfos = &command}; \
        TRY(submit(queue, 1, &batch, fence)); \
    } else { \
        VkSubmitInfo batch = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, \
            .commandBufferCount = 1, .pCommandBuffers = &cmd}; \
        TRY(QueueSubmit(queue, 1, &batch, fence)); \
    } \
    pending = 1; \
    AFTER_SUBMIT(); \
    TRY(WaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX)); \
    pending = 0; \
    TRY(InvalidateMappedMemoryRanges(device, 1, &range)); \
} while (0)
    size_t remaining = 0;
    const uint32_t *reference = probe_frozen_fg(&remaining);
    if (reference && remaining < CONTROL_WORDS) goto cleanup;
    report->staging_bytes = staging.allocation_bytes;
    for (unsigned mode = 0; mode < 2; ++mode) {
        report->stage = "unexpected allocation baseline";
        if (c->allocated != staging.allocation_bytes) goto cleanup;
        c->peak = c->allocated;
        unsigned d = mode ? 128 : 64;
        TRY(temporal_create(&t, c, get, barriers, inventory, count,
                            (VkExtent2D){N,N}, (VkExtent2D){d,d}));
        for (unsigned frame = 0; frame < 4; ++frame) {
            struct temporal_frame f = {.delta_seconds = .016f, .pre_exposure = 1, .exposure = 1,
                .near_plane = 1, .far_plane = 100, .tan_half_fov = 1, .reset = !frame || frame == 3};
            scene(mapped, f.reset ? 0 : frame);
            TRY(FlushMappedMemoryRanges(device, 1, &range));
            BEGIN_FRAME();
            if (!frame) temporal_initialize(&t, cmd);
            const unsigned offsets[] = {0,4,5,7,8};
            VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                .imageExtent = {N,N,1}};
            for (unsigned i = COLOR; i <= COMPOSITION; ++i) {
                copy.bufferOffset = offsets[i]*AREA*4;
                CmdCopyBufferToImage(cmd, staging.buffer, t.slots[i].image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
            }
            struct temporal_trace trace[TEMPORAL_PASSES];
            report->stage = "record reconstruction";
            if (!temporal_record(&t, cmd, &f, trace)) goto cleanup;
            report->stage = "reconstruction trace mismatch";
            for (unsigned i = 0; i < TEMPORAL_PASSES; ++i) {
                const struct temporal_trace *ref = oracle + report->temporal_passes;
                report->shader = trace[i].file;
                if (strcmp(trace[i].file, ref->file) ||
                    memcmp(trace[i].groups, ref->groups, sizeof ref->groups) ||
                    memcmp(trace[i].constants, ref->constants, sizeof ref->constants) ||
                    memcmp(trace[i].spd, ref->spd, sizeof ref->spd)) goto cleanup;
                ++report->temporal_passes;
            }
            copy.bufferOffset = INPUT*4;
            copy.imageExtent = (VkExtent3D){d,d,1};
            CmdCopyImageToBuffer(cmd, t.slots[OUTPUT].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
            SUBMIT_FRAME();
            report->stage = "invalid temporal output";
            if (!output(report, (float *)mapped + INPUT, d)) goto cleanup;
            temporal_commit(&t, &f);
        }
        report->peak_bytes[mode] = c->peak;
        temporal_destroy(&t);
        t.c = NULL;
    }
    if (c->allocated != staging.allocation_bytes) goto cleanup;
    c->peak = c->allocated;
    TRY(flow_create(&flow, c, get, barriers, inventory, count, (VkExtent2D){FLOW_SIDE,FLOW_SIDE}));
    report->stage = "optical flow binding or extent mismatch";
    if (!check_schedule(&flow, expected, report)) goto cleanup;
    report->shader = NULL;
    for (unsigned frame = 0; frame < FLOW_FRAMES; ++frame) {
        flow_scene(mapped, frame);
        TRY(FlushMappedMemoryRanges(device, 1, &range));
        BEGIN_FRAME();
        if (!frame) flow_initialize(&flow, cmd);
        VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
            .imageExtent = {FLOW_SIDE,FLOW_SIDE,1}};
        CmdCopyBufferToImage(cmd, staging.buffer, flow.resources[OF_COLOR].image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
        report->stage = "record optical flow";
        if (!flow_record(&flow, cmd, !frame)) goto cleanup;
        copy.bufferOffset = FLOW_OFFSET;
        copy.imageExtent = flow.resources[OF_FILTERED].extent;
        CmdCopyImageToBuffer(cmd, flow.resources[OF_FILTERED].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
        copy.bufferOffset = SCD_OFFSET;
        copy.imageExtent = flow.resources[OF_SCD].extent;
        CmdCopyImageToBuffer(cmd, flow.resources[OF_SCD].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
        copy.bufferOffset = HIST_OFFSET;
        copy.imageExtent = flow.resources[OF_PREV_HIST].extent;
        CmdCopyImageToBuffer(cmd, flow.resources[OF_PREV_HIST].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
        SUBMIT_FRAME();
        report->stage = "invalid flow histogram normalization";
        if (!check_histograms(report, (const float *)mapped + HIST_OFFSET/4)) goto cleanup;
        report->stage = "optical flow or scene decision mismatch";
        if (!flow_output(report, mapped, frame)) goto cleanup;
        if (reference) {
            const uint32_t *vectors = (const uint32_t *)mapped + FLOW_OFFSET/4;
            compare_vectors(&report->control, vectors, reference, FLOW_BLOCKS);
            compare_scene(&report->control, vectors+2*FLOW_BLOCKS, reference+2*FLOW_BLOCKS);
            reference += 2*FLOW_BLOCKS+3;
            remaining -= 2*FLOW_BLOCKS+3;
        }
        flow_commit(&flow, !frame);
    }
    /* Independent double-precision controls from tests/fsr31/scd.mjs. */
    for (unsigned frame = 0; frame < 4; ++frame) {
        unsigned test = frame/2, reset = !(frame%2);
        threshold_scene(mapped, reset ? 0 : 321+test);
        TRY(FlushMappedMemoryRanges(device, 1, &range));
        BEGIN_FRAME();
        VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
            .imageExtent = {FLOW_SIDE,FLOW_SIDE,1}};
        CmdCopyBufferToImage(cmd, staging.buffer, flow.resources[OF_COLOR].image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
        report->stage = "record scene threshold control";
        if (!flow_record(&flow, cmd, reset)) goto cleanup;
        copy.bufferOffset = SCD_OFFSET;
        copy.imageExtent = flow.resources[OF_SCD].extent;
        CmdCopyImageToBuffer(cmd, flow.resources[OF_SCD].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
        copy.bufferOffset = HIST_OFFSET;
        copy.imageExtent = flow.resources[OF_PREV_HIST].extent;
        CmdCopyImageToBuffer(cmd, flow.resources[OF_PREV_HIST].image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
        SUBMIT_FRAME();
        report->stage = "scene threshold control mismatch";
        if (!check_histograms(report, (const float *)mapped + HIST_OFFSET/4)) goto cleanup;
        const uint32_t *scd = (const uint32_t *)mapped + SCD_OFFSET/4;
        float score;
        memcpy(&score, scd, sizeof score);
        unsigned expected = reset ? 0 : test ? 450702 : 449370;
        if (!reset && score >= 0 && score <= 1) {
            report->threshold_scores[test] = (unsigned)(score*1000000+.5f);
            report->threshold_bits[test] = scd[1];
        }
        if (score != expected*1e-6f || scd[1] != (reset ? 0 : test) || scd[2]) goto cleanup;
        flow_commit(&flow, reset);
    }
    report->flow_peak = c->peak;
    flow_destroy(&flow);
    flow.c = NULL;
    report->stage = "optical flow allocation leak";
    if (c->allocated != staging.allocation_bytes) goto cleanup;
    UnmapMemory(device, staging.memory);
    mapped = NULL;
    radv_release(c, &staging);
    TRY(radv_allocate(c, &staging, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_FORMAT_UNDEFINED,
                      (VkExtent3D){0}, CAPTURE_BYTES));
    TRY(MapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    range.memory = staging.memory;
#ifdef OPENFRAME_VIDEO
    video_start();
#endif
    for (unsigned mode = 0; mode < 2; ++mode) {
        c->peak = c->allocated;
        struct fg_sample *sample = report->fg+mode;
        TRY(fg_create(&g, c, get, barriers, inventory, count, mode));
        VkImage previous = VK_NULL_HANDLE;
        for (unsigned frame = 0; frame < 4; ++frame) {
            int reset = frame == 3;
            if (reset) previous = VK_NULL_HANDLE;
            float *data = mapped;
            scene(data, reset ? 0 : frame);
#ifdef OPENFRAME_VIDEO
            video_original(data);
#endif
            if (!mode) {
                for (unsigned y = 0; y < FG_DISPLAY; ++y) for (unsigned x = 0; x < FG_DISPLAY; ++x)
                    memcpy(data+INPUT+4*(y*FG_DISPLAY+x), data+4*(y/2*N+x/2), 16);
            }
            TRY(FlushMappedMemoryRanges(device, 1, &range));
            BEGIN_FRAME();
            if (!frame) fg_initialize(&g, cmd);
            VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                .imageExtent = {N,N,1}};
            const unsigned offsets[] = {0,4,5,7,8};
            for (unsigned i = mode ? COLOR : DEPTH; i <= (mode ? COMPOSITION : MOTION); ++i) {
                VkImage target = mode ? g.temporal.slots[i].image : g.slots[i == DEPTH ? FG_DEPTH : FG_MOTION].image;
                copy.bufferOffset = offsets[i]*AREA*4;
                CmdCopyBufferToImage(cmd, staging.buffer, target, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
            }
            copy.imageExtent = (VkExtent3D){FG_DISPLAY,FG_DISPLAY,1};
            if (!mode) {
                copy.bufferOffset = INPUT*4;
                CmdCopyBufferToImage(cmd, staging.buffer, g.flow.resources[OF_COLOR].image,
                                     VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
            }
            struct fg_trace trace;
            report->stage = "FG dispatch or real history mismatch";
            struct capture capture = {.image = CmdCopyImageToBuffer, .buffer = CmdCopyBuffer,
                .staging = staging.buffer, .g = &g, .mode = mode, .id = frame+1,
                .reset = !frame || reset, .used = FG_BYTES + 9*256*4};
            g.observe = observe;
            g.observer = &capture;
            if (!fg_record(&g, cmd, frame+1, reset, &trace) ||
                !check_fg(&trace, fg_expected, previous, mode, sample) ||
                fg_record(&g, cmd, frame+2, 0, &trace)) goto cleanup;
            if (previous) {
                VkImage images[] = {trace.generated, previous, trace.current};
                for (unsigned i = 0; i < 3; ++i) {
                    copy.bufferOffset = i*RGBA_WORDS*4;
                    CmdCopyImageToBuffer(cmd, images[i], VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
                }
            }
#ifdef OPENFRAME_VIDEO
            else {
                copy.bufferOffset = 2*RGBA_WORDS*4;
                CmdCopyImageToBuffer(cmd, trace.current, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &copy);
            }
#endif
            VkBufferCopy counters = {0,3*RGBA_WORDS*4,64};
            CmdCopyBuffer(cmd, g.slots[FG_COUNTERS].buffer, staging.buffer, 1, &counters);
            copy.bufferOffset = FG_BYTES;
            copy.imageExtent = g.flow.resources[OF_PREV_HIST].extent;
            CmdCopyImageToBuffer(cmd, g.flow.resources[OF_PREV_HIST].image, VK_IMAGE_LAYOUT_GENERAL,
                                 staging.buffer, 1, &copy);
            SUBMIT_FRAME();
            report->stage = "invalid FG histogram normalization";
            if (!check_histograms(report, data + FG_BYTES/4)) goto cleanup;
            report->stage = "frozen FG identity mismatch";
            if (reference && !compare_snapshots(&capture, sample, mapped, &reference, &remaining)) goto cleanup;
            report->stage = "unexpected FG reset or cut";
            uint32_t age;
            memcpy(&age, data+3*RGBA_WORDS+1, sizeof age);
            if (age != (reset ? 0 : frame)) goto cleanup;
            report->stage = "invalid intermediate RGB";
            if (previous && !check_generated(sample, data)) goto cleanup;
#ifdef OPENFRAME_VIDEO
            video_frame(mode,frame,data+2*RGBA_WORDS,previous ? data : NULL);
#endif
            previous = trace.current;
            fg_commit(&g);
            report->stage = "FG commit mismatch";
            if (g.slots[FG_PREVIOUS].image != previous || g.flow.frame != age+1 ||
                g.temporal.frames != (mode ? age+1 : 0) || fg_record(&g, cmd, frame+1, 0, &trace)) goto cleanup;
            ++sample->real;
        }
        sample->peak = c->peak;
        fg_destroy(&g);
        report->stage = "FG allocation leak";
        if (c->allocated != staging.allocation_bytes) goto cleanup;
    }
    report->stage = "trailing frozen FG data";
    ok = remaining == 0;
cleanup:
    if (pending) DeviceWaitIdle(device);
    if (fence) DestroyFence(device, fence, NULL);
    if (pool) DestroyCommandPool(device, pool, NULL);
    if (mapped) UnmapMemory(device, staging.memory);
    radv_release(c, &staging);
    if (t.c) temporal_destroy(&t);
    if (flow.c) flow_destroy(&flow);
    fg_destroy(&g);
    return ok;
}
