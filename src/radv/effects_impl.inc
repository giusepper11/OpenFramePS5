#include "generation.h"
#include <stdlib.h>
#include <string.h>
#define OF_SHADERS_ONLY
#include "inventory.h"
#include "layers.h"
#include "present.h"
#ifdef SP_COMPACT_STABLE
#include "compact.h"
#endif

enum { W=1920, H=1080, X=3840, Y=2160, PIXELS=X*Y };
#define GENERAL VK_IMAGE_LAYOUT_GENERAL
#define FUNCTIONS(F) \
    F(GetDeviceQueue) F(CreateCommandPool) F(DestroyCommandPool) F(ResetCommandPool) \
    F(AllocateCommandBuffers) F(BeginCommandBuffer) F(EndCommandBuffer) \
    F(QueueSubmit) F(QueueWaitIdle) F(CmdCopyImage) F(CmdBlitImage) F(CmdCopyImageToBuffer) \
    F(CmdClearColorImage) F(MapMemory) F(UnmapMemory) F(InvalidateMappedMemoryRanges)

#ifdef SP_PROFILE
#include "memory_profile.h"
enum { PROFILE_STEPS=64, QUERY_COUNT=4+PROFILE_STEPS };
struct pass_cost {
    const char *name;
    unsigned level, samples;
    uint64_t sum, min, max;
};
struct gpu_profile {
    struct pass_cost rows[PROFILE_STEPS];
    unsigned order[PROFILE_STEPS], count, used, frames, valid, overflow;
};
#else
enum { QUERY_COUNT=4 };
#endif
struct of_compact {
#ifdef SP_PROFILE
    struct sp_memory memory;
    struct gpu_profile profile;
    unsigned timestamp_bits;
#ifdef SP_SCRATCH_CONTROL
    int separate_output;
#endif
#endif
    struct radv_context context;
    struct barriers barriers;
    struct generation generation;
#ifdef SP_COMPACT_STABLE
    struct compact_filter filter;
#endif
    struct temporal temporal;
    struct radv_pass rcas;
    struct radv_resource rcas_config;
    struct radv_layers layers;
    struct radv_present scanout;
    unsigned slot;
    int imported, direct, hold, probe;
    struct radv_hud hud;
    uint32_t *display;
    int correct;
    PFN_vkGetDeviceProcAddr get;
    VkQueryPool queries;
    PFN_vkDestroyQueryPool destroy_queries;
    PFN_vkCmdResetQueryPool reset_queries;
    PFN_vkCmdWriteTimestamp stamp;
    PFN_vkGetQueryPoolResults query_results;
    uint64_t tick_mask;
    double ns_per_tick;
    unsigned us[3];
    int timed;
    struct radv_resource staging, encoded;
    VkQueue queue;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    uint32_t *mapped;
    int initialized, mode, has_temporal, has_generation;
#define FIELD(name) PFN_vk##name name;
    FUNCTIONS(FIELD)
#undef FIELD
};

#ifdef SP_PROFILE
/* Use only the bounded formatter and binary writer already imported by the
 * PS5 viewer. A token larger than this buffer aborts the section. */
static int write_token(FILE *f,const char *text,int length,size_t capacity)
{
    if (length<0 || (size_t)length>=capacity) return -1;
    return fwrite(text,1,(size_t)length,f)==(size_t)length ? length : -1;
}
#define profile_write(file,...) write_token(file,token,snprintf(token,sizeof token,__VA_ARGS__),sizeof token)
#include "memory.inc"

/* Slots 0..3 remain the original whole-stage queries. Slots 4 onward
 * close contiguous intervals, including dependencies before each pass. */
static void profile_end(void *user, VkCommandBuffer cmd, const char *name, unsigned level)
{
    of_compact *e=user;
    struct gpu_profile *p=&e->profile;
    sp_memory_pass(e,name,level);
    unsigned i=0;
    while (i<p->count && (p->rows[i].level!=level || strcmp(p->rows[i].name,name))) ++i;
    if (i==PROFILE_STEPS || p->used==PROFILE_STEPS) {
        p->overflow=1;
        return;
    }
    if (i==p->count)
        p->rows[p->count++]=(struct pass_cost){.name=name,.level=level,.min=UINT64_MAX};
    if (e->queries) e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,4+p->used);
    p->order[p->used++]=i;
}

void of_compact_profile_reset(of_compact *e)
{
    if (!e) return;
    memset(&e->profile,0,sizeof e->profile);
    e->context.profile_user=e;
    e->context.profile_end=profile_end;
    sp_memory_reset(e);
}

int of_compact_profile_dump(of_compact *e, FILE *f)
{
    if (!e || !f || !e->context.profile_end) return 0;
    char token[256];
    e->context.profile_end=NULL;
    const struct gpu_profile *p=&e->profile;
    if (profile_write(f,"timer\t%u\t%u\t%u\t%llu\n",p->frames,p->valid,e->timestamp_bits,
                (unsigned long long)(e->ns_per_tick*1000+.5))<0) return 0;
    for (unsigned i=0;i<p->count;i++) {
        const struct pass_cost *s=p->rows+i;
        if (s->samples && profile_write(f,"gpu\t%s\t%u\t%u\t%llu\t%llu\t%llu\n",
            s->name,s->level,s->samples,(unsigned long long)s->sum,
            (unsigned long long)s->min,(unsigned long long)s->max)<0) return 0;
    }
    return sp_memory_dump(e,f) && !p->overflow;
}
#undef profile_write

static void profile_complete(of_compact *e,const uint64_t *ticks)
{
    struct gpu_profile *p=&e->profile;
    uint64_t previous=ticks[0], durations[PROFILE_STEPS];
    if (!p->used || p->overflow) return;
    for (unsigned i=0;i<p->used;i++) {
        uint64_t next=ticks[4+i];
        double ns=((next-previous)&e->tick_mask)*e->ns_per_tick;
        if (!(ns<UINT32_MAX*1000.)) return;
        durations[i]=(uint64_t)(ns+.5);
        previous=next;
    }
    for (unsigned i=0;i<p->used;i++) {
        struct pass_cost *s=&p->rows[p->order[i]];
        uint64_t ns=durations[i];
        s->sum+=ns;
        if (ns<s->min) s->min=ns;
        if (ns>s->max) s->max=ns;
        ++s->samples;
    }
    ++p->valid;
}
#endif

uint64_t of_compact_live(const of_compact *e)
{
    return e ? e->context.allocated : 0;
}

uint64_t of_compact_peak(const of_compact *e)
{
    return e ? e->context.peak : 0;
}

int of_compact_us(const of_compact *e, unsigned *up, unsigned *fg, unsigned *readback)
{
    if (!e || !up || !fg || !readback || !e->timed) return 0;
    *up=e->us[0];
    *fg=e->us[1];
    *readback=e->us[2];
    return 1;
}

#define TIMER_OWNER of_compact
#include "setup_timers.inc"
#undef TIMER_OWNER

/* The existing queue wait has completed. Do not introduce another wait. */
static void finish_timers(of_compact *e, int fg)
{
    e->timed=0;
    unsigned count=4;
#ifdef SP_PROFILE
    if (e->context.profile_end) {
        ++e->profile.frames;
        count+=e->profile.used;
    }
#endif
    uint64_t ticks[QUERY_COUNT];
    if (!e->queries || e->query_results(e->context.device,e->queries,0,count,sizeof ticks,
            ticks,sizeof *ticks,VK_QUERY_RESULT_64_BIT)!=VK_SUCCESS) return;
    for (unsigned i=0;i<3;i++) {
        uint64_t delta=(ticks[i+1]-ticks[i])&e->tick_mask;
        double us=delta*e->ns_per_tick/1000.;
        if (!(us<UINT32_MAX)) return;
        e->us[i]=(unsigned)(us+.5);
    }
    if (!fg) e->us[1]=0;
    e->timed=1;
#ifdef SP_PROFILE
    if (e->context.profile_end) profile_complete(e,ticks);
#endif
}

static void release_readback(of_compact *e)
{
    struct radv_context *c=&e->context;
    if (e->mapped) e->UnmapMemory(c->device,e->staging.memory);
    e->mapped=NULL;
    radv_release(c,&e->staging);
    radv_release(c,&e->encoded);
}

static int create_readback(of_compact *e)
{
    struct radv_context *c=&e->context;
    void *map;
    if (radv_allocate(c,&e->encoded,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                      VK_FORMAT_B8G8R8A8_SRGB,(VkExtent3D){X,Y,1},0) ||
        radv_allocate(c,&e->staging,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                      VK_FORMAT_UNDEFINED,(VkExtent3D){0},2*PIXELS*sizeof(uint32_t)) ||
        e->MapMemory(c->device,e->staging.memory,0,VK_WHOLE_SIZE,0,&map)) {
        release_readback(e);
        return 0;
    }
    e->mapped=map;
    return 1;
}

static void exchange_input(struct radv_resource *a,struct radv_resource *b)
{
    struct radv_resource swap=*a;
    *a=*b;
    *b=swap;
}

static void rotate_depth(of_compact *e)
{
    exchange_input(&e->layers.old_depth,e->generation.slots+FG_DEPTH);
}

static void release_effects(of_compact *e)
{
    if (!e) return;
    struct radv_context *c=&e->context;
    if (e->pool) e->DestroyCommandPool(c->device,e->pool,NULL);
#ifdef SP_COMPACT_STABLE
    compact_destroy(&e->filter,c);
#endif
    radv_retire(c,&e->rcas);
    radv_release(c,&e->rcas_config);
    if (e->imported) radv_present_destroy(&e->scanout);
    if (e->has_generation) radv_layers_destroy(&e->layers,&e->generation);
    if (e->queries) e->destroy_queries(c->device,e->queries,NULL);
    release_readback(e);
    if (e->has_temporal) temporal_destroy(&e->temporal);
    if (e->has_generation) fg_destroy(&e->generation);
}

void of_compact_destroy(of_compact *e)
{
    release_effects(e);
    free(e);
}

LOCAL void set_layers(of_compact *e, int enable)
{
    e->correct=!!enable;
}

#ifdef SP_SCRATCH_CONTROL
void sp_separate_output(of_compact *e,int separate)
{
    e->separate_output=!!separate;
}
#endif

int of_compact_import_display(of_compact *e, void *base)
{
    if (!e || e->imported || !base) return 0;
    if (!radv_present_init(&e->scanout,&e->context,e->get,base)) return 0;
    e->display=base;
    return e->imported=1;
}

LOCAL void set_output(of_compact *e, int direct, unsigned slot, int hold, int probe,
               const struct radv_hud *hud)
{
    e->direct=e->imported && direct;
    e->slot=slot%4;
    e->hold=hold;
    e->probe=probe;
    if (hud) e->hud=*hud;
    else e->hud.width=0;
}

static of_compact *create_effects(const of_fsr_radv_device *d, const char **error,
                                  uint64_t limit, of_compact **partial)
{
    if (!error) return NULL;
    *error="Vulkan device";
    if (!d || !d->device || !d->resolve || !d->physical || !d->instance) return NULL;
    PFN_vkGetDeviceProcAddr get=(PFN_vkGetDeviceProcAddr)d->resolve(d->instance,"vkGetDeviceProcAddr");
    PFN_vkGetPhysicalDeviceMemoryProperties memory=(PFN_vkGetPhysicalDeviceMemoryProperties)
        d->resolve(d->instance,"vkGetPhysicalDeviceMemoryProperties");
    if (!get || !memory) return NULL;
    of_compact *e=calloc(1,sizeof *e);
    if (!e) return NULL;
    struct radv_context *c=&e->context;
    c->limit=limit;
    c->device=d->device;
    e->get=get;
    memory(d->physical,&c->memory);
#define LOAD(obj,name) obj->name=(PFN_vk##name)get(d->device,"vk" #name); \
    if (!obj->name) { *error="vk" #name; goto fail; }
#define RADV(name) LOAD(c,name)
#define APP(name) LOAD(e,name)
    RADV_FUNCTIONS(RADV)
    FUNCTIONS(APP)
#undef APP
#undef RADV
#undef LOAD
    e->barriers.legacy=(PFN_vkCmdPipelineBarrier)get(d->device,"vkCmdPipelineBarrier");
    e->GetDeviceQueue(d->device,d->family,0,&e->queue);
    if (!e->queue || !e->barriers.legacy) goto fail;
    VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex=d->family};
    VkCommandPool handle;
    if (e->CreateCommandPool(d->device,&pool,NULL,&handle)) goto fail;
    e->pool=handle;
    VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=e->pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    if (e->AllocateCommandBuffers(d->device,&alloc,&e->cmd)) goto fail;
    const uint32_t count=sizeof inventory/sizeof inventory[0];
    VkExtent2D render={W,H}, display={X,Y};
#ifdef SP_COMPACT
    display=render;
#endif
    /* FSR output is consumed by RCAS or copied to OF_COLOR before
     * generation's prepare barrier and clear. FG owns the shared image. */
    *error="frame generation creation";
    if (fg_create_sized(&e->generation,c,get,e->barriers,inventory,count,0,render,display)) goto fail;
    e->has_generation=1;
#ifdef SP_COMPACT_STABLE
    *error="compact filter";
    if (!compact_create(&e->filter,&e->generation)) goto fail;
#endif
#ifndef SP_COMPACT
    *error="temporal creation";
    if (temporal_create_borrowed(&e->temporal,c,get,e->barriers,inventory,count,render,display,
                                 e->generation.slots+FG_RESULT)) goto fail;
    e->has_temporal=1;
    *error="RCAS creation";
    unsigned ix=0;
    while (ix<count && strcmp(inventory[ix].name,"ffx_fsr3upscaler_rcas_pass.forward.spv")) ++ix;
    if (ix==count || radv_compile(c,inventory+ix,&e->rcas) ||
        radv_allocate(c,&e->rcas_config,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                      VK_FORMAT_UNDEFINED,(VkExtent3D){0},16)) goto fail;
#endif
    e->correct=1;
    setup_timers(e,d);
    *error=NULL;
    return e;
fail:
    if (partial) *partial=e;
    else of_compact_destroy(e);
    return NULL;
}

of_compact *of_compact_create(const of_fsr_radv_device *d, const char **error)
{
#ifdef SP_COMPACT
    return create_effects(d,error,256ull<<20,NULL);
#else
    return create_effects(d,error,0,NULL);
#endif
}

#ifdef SP_BUDGET
int of_compact_budget_trial(const of_fsr_radv_device *d,uint64_t limit,of_compact_trial *trial)
{
    if (!trial) return -1;
    *trial=(of_compact_trial){.limit=limit};
    if (!limit) return -1;
    const char *error=NULL;
    of_compact *partial=NULL;
    of_compact *e=create_effects(d,&error,limit,&partial);
    int fit=e!=NULL;
    if (!fit) e=partial;
    if (!e) return -1;
    release_effects(e);
    trial->peak=e->context.peak;
    trial->denied=e->context.denied;
    trial->remaining=e->context.allocated;
    trial->handles=e->context.live;
    free(e);
    if (trial->remaining || trial->handles || trial->peak>limit ||
        (fit && trial->denied) || (!fit && !trial->denied)) return -1;
    return fit;
}
#endif

static void copy(of_compact *e, VkImage src, VkImage dst, unsigned w, unsigned h)
{
    VkImageCopy region={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.extent={w,h,1}};
    e->CmdCopyImage(e->cmd,src,GENERAL,dst,GENERAL,1,&region);
}

static void blit(of_compact *e, VkImage src, VkImage dst, int w, int h)
{
    VkImageBlit region={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .srcOffsets={{0,0,0},{w,h,1}},.dstOffsets={{0,0,0},{(int)e->generation.display.width,(int)e->generation.display.height,1}}};
    e->CmdBlitImage(e->cmd,src,GENERAL,dst,GENERAL,1,&region,VK_FILTER_NEAREST);
}

static void readback(of_compact *e, VkImage image, int second)
{
    VkBufferImageCopy region={.bufferOffset=second*PIXELS*sizeof(uint32_t),
        .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={X,Y,1}};
    radv_dependency(e->barriers,e->cmd);
    blit(e,image,e->encoded.image,X,Y);
    radv_dependency(e->barriers,e->cmd);
    e->CmdCopyImageToBuffer(e->cmd,e->encoded.image,GENERAL,e->staging.buffer,1,&region);
}

/* Sharpen the display output only. Temporal history stays unsharpened and
 * the same post-RCAS image feeds both interpolation and real presentation. */
static int sharpen(of_compact *e, struct temporal *t, unsigned level)
{
    struct radv_resource bindings[]={t->slots[EXPOSURE], t->slots[OUTPUT],
        e->generation.flow.resources[OF_COLOR], e->rcas_config};
    for (unsigned i=0;i<2;i++) {
        bindings[i].type=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        bindings[i].sampled_layout=GENERAL;
    }
    if (!radv_bind(&e->context,&e->rcas,bindings,4)) return 0;
    /* FsrRcasCon: exp2(-(2 - 2*sharpness)). The pinned FP32 variant reads
     * only the first word, not the packed FP16 duplicate. */
    const float strengths[]={0,.3535533905932738f,.5f,.7071067811865476f};
    float constants[4]={strengths[level],0,0,0};
    t->update(e->cmd,e->rcas_config.buffer,0,sizeof constants,constants);
    radv_dependency(e->barriers,e->cmd);
    t->pipeline(e->cmd,VK_PIPELINE_BIND_POINT_COMPUTE,e->rcas.pipeline);
    t->bind(e->cmd,VK_PIPELINE_BIND_POINT_COMPUTE,e->rcas.layout,0,1,&e->rcas.set,0,NULL);
    t->dispatch(e->cmd,(X+15)/16,(Y+15)/16,1);
    radv_dependency(e->barriers,e->cmd);
    return 1;
}

#ifndef SP_COMPACT_PAIR
int sp_effects_run(of_compact *e, const of_compact_inputs *in, int fsr, int fg, int reset,
                   const float jitter[2], float delta_seconds, float tan_half_fov,
                   const uint32_t **real, const uint32_t **generated, const char **error)
{
    return record_frame(e,in,fsr,fg,reset,0,0,jitter,delta_seconds,tan_half_fov,
                             real,generated,error);
}

#define INTERNAL
#else
#define INTERNAL static
#endif
INTERNAL int record_frame(of_compact *e, const of_compact_inputs *in, int fsr, int fg, int reset,
                      int native, unsigned sharpness, const float jitter[2],
#ifdef SP_COMPACT_PAIR
                      float far_plane,
#endif
                      float delta_seconds, float tan_half_fov,
                      const uint32_t **real, const uint32_t **generated, const char **error)
{
    *real=*generated=NULL;
    *error="effect inputs";
    if (!e || !in || !in->color || !in->depth || !in->motion || !jitter ||
        !(delta_seconds>0 && tan_half_fov>0) || (native && fg) || sharpness>3) return 0;
#ifdef SP_COMPACT
    if (fsr || native || !e->direct || e->probe) return 0;
#ifdef SP_COMPACT_STABLE
    if (fg && (!in->front || !in->reactive_view)) return 0;
#endif
#endif
    int mode=!!fsr + 2*!!fg + 4*!!native + (fsr ? 8*(int)sharpness : 0);
    struct temporal_frame frame={.jitter={jitter[0],jitter[1]},.delta_seconds=delta_seconds,
        .pre_exposure=1,.exposure=1,.near_plane=.05f,.far_plane=FAR_PLANE,.tan_half_fov=tan_half_fov,
        .reset=reset || !e->initialized || e->mode!=mode};
    VkDevice dev=e->context.device;
    VkCommandBuffer cmd=e->cmd;
    struct generation *g=&e->generation;
    struct temporal *t=&e->temporal;
    /* The preceding synchronous run has retired. Release unused storage
     * before allocating replacements, including during a temporal resize. */
    int linear=!e->direct || e->probe;
    int layers=fg && e->correct;
    if (!linear && e->mapped) release_readback(e);
    if (!layers && e->layers.old_depth.image) radv_layers_destroy(&e->layers,g);
    /* Native AA and upscaling never share history. Recycle the memory on a
     * profile change after the preceding synchronous submission has retired. */
    VkExtent2D render=native?(VkExtent2D){X,Y}:(VkExtent2D){W,H};
    int resize=fsr && t->render.width!=render.width;
    const struct radv_resource *output=g->slots+FG_RESULT;
#ifdef SP_SCRATCH_CONTROL
    if (e->separate_output) output=NULL;
    resize|=fsr && t->borrowed_output!=(output!=NULL);
#endif
    if (resize) {
        *error="temporal resize";
        temporal_destroy(t);
        e->has_temporal=0;
        if (temporal_create_borrowed(t,&e->context,e->get,e->barriers,inventory,
                sizeof inventory/sizeof inventory[0],render,(VkExtent2D){X,Y},output)) return 0;
        e->has_temporal=1;
        frame.reset=1;
    }
    int new_readback=linear && !e->mapped;
    int new_layers=layers && !e->layers.old_depth.image;
    *error="disocclusion creation";
    if (new_layers && !radv_layers_create(&e->layers,g)) return 0;
    *error="effect readback";
    if (new_readback && !create_readback(e)) return 0;
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    *error="effect command buffer";
    if (e->ResetCommandPool(dev,e->pool,0) || e->BeginCommandBuffer(cmd,&begin)) return 0;
    if (!e->initialized) {
        if (e->has_temporal) temporal_initialize(&e->temporal,cmd);
        fg_initialize(g,cmd);
    } else if (resize) temporal_initialize(t,cmd);
    if (new_layers) {
        radv_transition(e->barriers,cmd,e->layers.old_depth.image,VK_IMAGE_LAYOUT_UNDEFINED,GENERAL,
                        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_ACCESS_TRANSFER_WRITE_BIT);
        /* When enabling correction without a cut, the last frame's depth
         * is still in FG_DEPTH. Preserve it before uploading the new input. */
        if (!frame.reset) rotate_depth(e);
    }
    if (new_readback)
        radv_transition(e->barriers,cmd,e->encoded.image,VK_IMAGE_LAYOUT_UNDEFINED,GENERAL,
                        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_ACCESS_TRANSFER_WRITE_BIT);
    radv_dependency(e->barriers,cmd);
#ifdef SP_PROFILE
    if (e->context.profile_end) {
        e->profile.used=0;
        sp_memory_begin(e,frame.reset);
    }
#endif
    if (e->queries) {
        e->reset_queries(cmd,e->queries,0,QUERY_COUNT);
#ifdef SP_PROFILE
        if (e->context.profile_end)
            e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,0);
        else
#endif
        e->stamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,e->queries,0);
    }
    VkImage current=g->flow.resources[OF_COLOR].image, mid=VK_NULL_HANDLE;
#ifdef SP_COMPACT_STABLE
    if (fg) {
        copy(e,in->depth,g->slots[FG_DEPTH].image,W,H);
        copy(e,in->motion,g->slots[FG_MOTION].image,W,H);
        radv_profile_end(&e->context,cmd,"fg.inputs",0);
        *error="compact resolve";
        if (!compact_record(&e->filter,g,cmd,in->front,in->reactive_view,&frame)) return 0;
        /* Preserve real depth after the filter has consumed the previous frame. */
        copy(e,in->depth,e->filter.depth.image,W,H);
        radv_dependency(e->barriers,cmd);
        radv_profile_end(&e->context,cmd,"compact.resolve",0);
    } else
#endif
    if (fsr) {
        copy(e,in->color,t->slots[COLOR].image,t->render.width,t->render.height);
        copy(e,in->depth,t->slots[DEPTH].image,t->render.width,t->render.height);
        copy(e,in->motion,t->slots[MOTION].image,t->render.width,t->render.height);
        temporal_masks(t,cmd,in->reactive,in->composition);
        radv_profile_end(&e->context,cmd,"fsr.inputs",0);
        struct temporal_trace trace[TEMPORAL_PASSES];
        *error="temporal recording";
        if (!temporal_record(t,cmd,&frame,trace)) return 0;
        if (sharpness) {
            *error="RCAS recording";
            if (!sharpen(e,t,sharpness)) return 0;
            radv_profile_end(&e->context,cmd,e->rcas.shader->name,0);
        } else {
            copy(e,t->slots[OUTPUT].image,current,X,Y);
            radv_profile_end(&e->context,cmd,"fsr.copy",0);
        }
    } else {
#ifdef SP_FP16
        /* The scene remains RGBA32F. A copy would require equal texel sizes. */
        if (native) blit(e,in->color,current,X,Y);
#else
        if (native) copy(e,in->color,current,X,Y);
#endif
        else blit(e,in->color,current,W,H);
        radv_profile_end(&e->context,cmd,"bypass",0);
    }
    if (e->queries) e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,1);
    if (fg) {
#ifndef SP_COMPACT_STABLE
        if (fsr) {
            /* Non-native FSR and FG consume identical, unmodified inputs.
             * FSR descriptors already point to this frame's uploads. Exchange
             * ownership so layer rotation keeps this depth after submission.
             * Both recorders rebind after the synchronous wait. */
            exchange_input(t->slots+DEPTH,g->slots+FG_DEPTH);
            exchange_input(t->slots+MOTION,g->slots+FG_MOTION);
        } else {
            copy(e,in->depth,g->slots[FG_DEPTH].image,W,H);
            copy(e,in->motion,g->slots[FG_MOTION].image,W,H);
            radv_profile_end(&e->context,cmd,"fg.inputs",0);
        }
#endif
        struct fg_trace trace;
        *error="frame generation recording";
        if (!fg_record_frame(g,cmd,g->last_id+1,&frame,&trace)) return 0;
        mid=trace.generated;
        if (mid && e->correct && !radv_layers_record(&e->layers,g,cmd,in->background,in->layer,in->front)) {
            *error="disocclusion recording";
            return 0;
        }
    }
    if (e->queries) e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,2);
    unsigned next=(e->slot+1)%4;
    if (e->direct) {
        *error="VideoOut recording";
        const struct radv_resource *endpoint=&g->flow.resources[OF_COLOR];
        if (!radv_present_pair_hud(&e->scanout,cmd,e->hud.width?&e->hud:NULL,!!mid)) return 0;
#ifdef SP_COMPACT_GUARD
        if (mid) {
            if (!radv_present_record_pair(&e->scanout,cmd,&g->slots[FG_RESULT],e->slot,
                                          &g->slots[FG_PREVIOUS],endpoint)) return 0;
        } else
#endif
        if (!radv_present_record(&e->scanout,cmd,mid?&g->slots[FG_RESULT]:endpoint,e->slot)) return 0;
#ifdef SP_COMPACT_PAIR
        radv_profile_end(&e->context,cmd,mid?"present.pair":"present.real",0);
        if (!mid && e->hold) {
#else
        radv_profile_end(&e->context,cmd,mid?"present.mid":"present.real",0);
        if (mid || e->hold) {
#endif
            if (!radv_present_record(&e->scanout,cmd,endpoint,next)) return 0;
            radv_profile_end(&e->context,cmd,mid?"present.real":"present.hold",0);
        }
    }
    if (linear) {
        readback(e,current,0);
        radv_profile_end(&e->context,cmd,"readback.real",0);
        if (mid) {
            readback(e,mid,1);
            radv_profile_end(&e->context,cmd,"readback.mid",0);
        }
        VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
        e->barriers.legacy(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                           0,1,&host,0,NULL,0,NULL);
    }
    if (e->queries) e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,3);
    VkSubmitInfo batch={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=e->staging.memory,.size=VK_WHOLE_SIZE};
    *error="effect submission";
    if (e->EndCommandBuffer(cmd)) return 0;
    *error="queue submission";
    if (e->QueueSubmit(e->queue,1,&batch,VK_NULL_HANDLE)) return 0;
    *error="queue completion";
    if (e->QueueWaitIdle(e->queue) || (linear && e->InvalidateMappedMemoryRanges(dev,1,&range))) return 0;
    finish_timers(e,fg);
    if (fg) {
        fg_commit(g);
        /* Rotate the undilated depth after completion, including reset frames.
         * The next FG recording rebinds its descriptors before dispatch. */
        if (layers) rotate_depth(e);
    }
    if (fsr) temporal_commit(t,&frame);
    e->initialized=1;
    e->mode=mode;
    enum { stride_words=33554432/4 };
    *real=linear ? e->mapped : e->display+(mid?next:e->slot)*stride_words;
    if (mid) *generated=linear ? e->mapped+PIXELS : e->display+e->slot*stride_words;
    *error=NULL;
    return 1;
}
