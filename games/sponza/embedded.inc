/* Scene submission, timing, display slots and fences belong to the viewer. */
#include <openframe/fg_vulkan.h>
#include "present.h"
#include <stdlib.h>
#include <math.h>

#define HOST_FUNCTIONS(F) F(GetDeviceQueue) F(CreateCommandPool) F(DestroyCommandPool) \
    F(ResetCommandPool) F(AllocateCommandBuffers) F(BeginCommandBuffer) F(EndCommandBuffer) \
    F(CreateFence) F(DestroyFence) F(ResetFences) F(WaitForFences) F(QueueSubmit) F(CmdPipelineBarrier)

enum { QUERY_COUNT=3 };
struct sp_effects {
    of_fg_context *sdk;
    struct radv_context context;
    struct radv_resource mid;
    struct radv_present display;
    struct radv_hud hud;
    PFN_vkGetDeviceProcAddr get;
    VkQueue queue;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkFence fence;
    VkQueryPool queries;
    PFN_vkDestroyQueryPool destroy_queries;
    PFN_vkCmdResetQueryPool reset_queries;
    PFN_vkCmdWriteTimestamp stamp;
    PFN_vkGetQueryPoolResults query_results;
    double ns_per_tick;
    uint64_t tick_mask,extra,total[2],last[2];
    unsigned timestamp_bits,count,slot;
    int direct,hold,initialized,measure,correct,previous_fg;
    uint32_t *base;
#define FIELD(name) PFN_vk##name name;
    HOST_FUNCTIONS(FIELD)
#undef FIELD
};
#define TIMER_OWNER sp_effects
#include "setup_timers.inc"
#undef TIMER_OWNER

#ifdef SP_HANGAR
#define PROFILE_LAYERS 0
#else
#define PROFILE_LAYERS 1
#endif
static const of_fg_config profile={.width=SP_W,.height=SP_H,.borrow_inputs=1,.budget=256ull<<20};

static uint64_t requirement(const of_fsr_radv_device *d)
{
    return PROFILE_LAYERS ? of_fg_required_layered(d,&profile) : of_fg_required(d,&profile);
}

/* Plan SDK allocations without constructing pipelines or allocating backing.
 * The host's additional surfaces are measured below after import and draw. */
int sp_budget_trial(const of_fsr_radv_device *d,uint64_t limit,sp_trial *trial)
{
    if (!trial || !limit) return -1;
    uint64_t needed=requirement(d);
    if (!needed) return -1;
    *trial=(sp_trial){.limit=limit,.denied=needed>limit?needed:0};
    return needed<=limit;
}

void sp_effects_destroy(sp_effects *e)
{
    if (!e) return;
    VkDevice d=e->context.device;
    if (e->pool) e->DestroyCommandPool(d,e->pool,NULL);
    if (e->fence) e->DestroyFence(d,e->fence,NULL);
    if (e->queries) e->destroy_queries(d,e->queries,NULL);
    radv_present_destroy(&e->display);
    radv_release(&e->context,&e->mid);
    of_fg_destroy(e->sdk);
    free(e);
}

sp_effects *sp_effects_create(const of_fsr_radv_device *d,const char **error)
{
    *error="embedded device";
    uint64_t bytes=requirement(d);
    if (!bytes || bytes>=profile.budget) return NULL;
    sp_effects *e=calloc(1,sizeof *e);
    if (!e) return NULL;
    e->correct=PROFILE_LAYERS;
    e->sdk=PROFILE_LAYERS ? of_fg_create_layered(d,&profile,error) : of_fg_create_ex(d,&profile,error);
    if (!e->sdk) goto fail;
    *error="viewer resources";
    if (bytes!=of_fg_peak(e->sdk)) goto fail;
    struct radv_context *c=&e->context;
    c->device=d->device;
    c->limit=profile.budget-bytes;
    e->get=(PFN_vkGetDeviceProcAddr)d->resolve(d->instance,"vkGetDeviceProcAddr");
    PFN_vkGetPhysicalDeviceMemoryProperties memory=(PFN_vkGetPhysicalDeviceMemoryProperties)
        d->resolve(d->instance,"vkGetPhysicalDeviceMemoryProperties");
    memory(d->physical,&c->memory);
#define LOAD(obj,name) obj->name=(PFN_vk##name)e->get(d->device,"vk" #name); if (!obj->name) goto fail;
#define BACK(name) LOAD(c,name)
#define HOST(name) LOAD(e,name)
    RADV_FUNCTIONS(BACK)
    HOST_FUNCTIONS(HOST)
#undef HOST
#undef BACK
#undef LOAD
    e->GetDeviceQueue(d->device,d->family,0,&e->queue);
    VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=d->family};
    VkCommandPool handle;
    if (!e->queue || e->CreateCommandPool(d->device,&pool,NULL,&handle)) goto fail;
    e->pool=handle;
    VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=e->pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VkFenceCreateInfo info={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    if (e->AllocateCommandBuffers(d->device,&alloc,&e->cmd) ||
        e->CreateFence(d->device,&info,NULL,&fence)) goto fail;
    e->fence=fence;
    if (radv_allocate(c,&e->mid,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,RADV_DISPLAY_COLOR,
                      (VkExtent3D){SP_W,SP_H,1},0)) goto fail;
    setup_timers(e,d);
    if (!e->queries) goto fail;
    *error=NULL;
    return e;
fail:
    sp_effects_destroy(e);
    return NULL;
}

int sp_import_display(sp_effects *e,void *base)
{
    if (!e || e->base || !radv_present_init(&e->display,&e->context,e->get,base)) return 0;
    e->base=base;
    return 1;
}

void sp_output(sp_effects *e,int direct,unsigned slot,int hold,int probe,const struct radv_hud *hud)
{
    e->slot=slot%4;
    e->direct=direct && !probe;
    e->hold=hold;
    if (hud) e->hud=*hud;
    else e->hud.width=0;
}
void sp_effects_control(sp_effects *e,int enable) { e->correct=!!enable; }
uint64_t sp_effects_live(const sp_effects *e)
{ return e?of_fg_peak(e->sdk)+e->context.allocated+e->extra:0; }
uint64_t sp_effects_peak(const sp_effects *e)
{ return e?of_fg_peak(e->sdk)+e->context.peak+e->extra:0; }
void sp_profile_reset(sp_effects *e)
{
    e->count=0;
    e->total[0]=e->total[1]=0;
    e->measure=1;
}
int sp_profile_dump(sp_effects *e,FILE *file)
{
    char row[256];
    e->measure=0;
    int n=snprintf(row,sizeof row,"embedded\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
        e->count,(unsigned long long)e->total[0],(unsigned long long)e->total[1],
        (unsigned long long)of_fg_peak(e->sdk),(unsigned long long)e->context.peak,
        (unsigned long long)e->extra,(unsigned long long)sp_effects_peak(e));
    return n>0 && (size_t)n<sizeof row && fwrite(row,1,(size_t)n,file)==(size_t)n;
}
int sp_effects_us(const sp_effects *e,unsigned *up,unsigned *fg,unsigned *present)
{
    if (!e || !e->initialized) return 0;
    *up=0;
    *fg=(unsigned)(e->last[0]/1000);
    *present=(unsigned)(e->last[1]/1000);
    return 1;
}

int sp_effects_run_ex(sp_effects *e,const sp_inputs *in,int fsr,int fg,int reset,
                      int native,unsigned sharpness,const float j[2],float dt,float fov,
                      const uint32_t **real,const uint32_t **mid,const char **error)
{
    *real=*mid=NULL;
    *error="embedded inputs";
    if (!e || !in || !in->draw || !e->base || !e->direct || !j || fsr || native ||
        sharpness>3 || e->correct!=PROFILE_LAYERS) return 0;
    e->extra=in->extra_bytes;
    if (sp_effects_peak(e)>profile.budget) return 0;
    VkDevice d=e->context.device;
    VkCommandBuffer cmd=e->cmd;
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    if (e->ResetCommandPool(d,e->pool,0) || e->BeginCommandBuffer(cmd,&begin)) return 0;
    e->reset_queries(cmd,e->queries,0,QUERY_COUNT);
    if (!e->initialized)
        radv_transition((struct barriers){.legacy=e->CmdPipelineBarrier},cmd,e->mid.image,
            VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            0,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
    e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,0);
    int cut=reset || !e->previous_fg || !fg;
    of_fg_frame frame={.depth_view=in->depth_view,.motion_view=in->motion_view,
        .previous_depth_view=cut?in->depth_view:in->previous_depth,
        .front=in->front,.reactive_view=in->reactive_view,.output=e->mid.image,.output_view=e->mid.view,
        .delta_seconds=dt,.tan_half_fov=fov,.far_plane=SP_FAR,.reset=cut,.jitter={j[0],j[1]}};
    int generated;
    int ok=PROFILE_LAYERS ?
        of_fg_record_layered(e->sdk,cmd,&frame,in->background,in->layer,&generated,error) :
        of_fg_record(e->sdk,cmd,&frame,&generated,error);
    if (!ok) return 0;
    *error="embedded presentation";
    e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,1);
    struct radv_resource current={.extent={SP_W,SP_H,1},.format=RADV_DISPLAY_COLOR,
                                  .type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE},previous=current;
    if (!of_fg_pending_views(e->sdk,&previous.view,&current.view)) return 0;
    unsigned next=(e->slot+1)%4;
    if (!radv_present_pair_hud(&e->display,cmd,e->hud.width?&e->hud:NULL,generated)) return 0;
    if (generated) {
        if (!radv_present_record_pair(&e->display,cmd,&e->mid,e->slot,&previous,&current)) return 0;
    } else if (!radv_present_record(&e->display,cmd,&current,e->slot) ||
               (e->hold && !radv_present_record(&e->display,cmd,&current,next))) return 0;
    e->stamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,e->queries,2);
    VkCommandBuffer commands[]={in->draw,cmd};
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=2,.pCommandBuffers=commands};
    *error="viewer fence";
    if (e->EndCommandBuffer(cmd) || e->ResetFences(d,1,&e->fence) ||
        e->QueueSubmit(e->queue,1,&submit,e->fence) ||
        e->WaitForFences(d,1,&e->fence,VK_TRUE,UINT64_MAX) || !of_fg_complete(e->sdk)) return 0;
    e->initialized=1;
    e->previous_fg=!!fg;
    uint64_t ticks[3];
    if (e->query_results(d,e->queries,0,3,sizeof ticks,ticks,sizeof *ticks,VK_QUERY_RESULT_64_BIT)) return 0;
    for (int i=0;i<2;i++) {
        e->last[i]=(uint64_t)(((ticks[i+1]-ticks[i])&e->tick_mask)*e->ns_per_tick+.5);
        if (e->measure) e->total[i]+=e->last[i];
    }
    if (e->measure) ++e->count;
    *real=e->base+(generated?next:e->slot)*(RADV_PRESENT_STRIDE/4);
    if (generated) *mid=e->base+e->slot*(RADV_PRESENT_STRIDE/4);
    *error=NULL;
    return 1;
}
int sp_effects_run(sp_effects *e,const sp_inputs *in,int fsr,int fg,int reset,
                   const float j[2],float dt,float fov,const uint32_t **real,const uint32_t **mid,const char **error)
{ return sp_effects_run_ex(e,in,fsr,fg,reset,0,0,j,dt,fov,real,mid,error); }
