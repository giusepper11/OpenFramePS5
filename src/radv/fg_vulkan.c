#define VK_NO_PROTOTYPES
#include <openframe/fg_vulkan.h>
#include "compact.h"
#include "layers.h"
#define OF_SHADERS_ONLY
#include "inventory.h"
#include <math.h>
#include <stdlib.h>

struct of_fg_context {
    struct radv_context vk;
    struct generation generation;
    struct compact_filter filter;
    struct radv_layers layers;
    int failed, layered;
};

uint64_t of_fg_budget(void) { return 256ull<<20; }
uint64_t of_fg_peak(const of_fg_context *e) { return e ? e->vk.peak : 0; }

void of_fg_destroy(of_fg_context *e)
{
    if (!e) return;
    radv_layers_destroy(&e->layers,&e->generation);
    compact_destroy(&e->filter,&e->vk);
    fg_destroy(&e->generation);
    free(e);
}

static of_fg_context *create(const of_fsr_radv_device *d,const of_fg_config *cfg,
                             int measure,int layered,const char **error)
{
    if (!error) return NULL;
    *error="FG configuration";
    if ((layered && cfg && !cfg->borrow_inputs) || !d || d->version!=OF_FSR_VERSION || d->size<sizeof *d || !d->device ||
        !d->physical || !d->instance || !d->resolve || !cfg ||
        !((cfg->width==1920 && cfg->height==1080) || (cfg->width==1280 && cfg->height==720)) ||
        (!!cfg->allocate != !!cfg->release) ||
        (!measure && (!cfg->budget || cfg->budget>of_fg_budget()))) return NULL;

    *error="FG Vulkan dispatch";
    PFN_vkGetDeviceProcAddr get=(PFN_vkGetDeviceProcAddr)d->resolve(d->instance,"vkGetDeviceProcAddr");
    PFN_vkGetPhysicalDeviceMemoryProperties memory=(PFN_vkGetPhysicalDeviceMemoryProperties)
        d->resolve(d->instance,"vkGetPhysicalDeviceMemoryProperties");
    if (!get || !memory) return NULL;
    struct barriers barriers={.legacy=(PFN_vkCmdPipelineBarrier)get(d->device,"vkCmdPipelineBarrier")};
    if (!barriers.legacy) return NULL;
    of_fg_context *e=calloc(1,sizeof *e);
    if (!e) return NULL;
    struct radv_context *c=&e->vk;
    c->device=d->device;
    c->measure=measure;
    c->limit=measure?0:cfg->budget;
    c->borrow_inputs=cfg->borrow_inputs;
    c->user=cfg->user;
    c->allocate=cfg->allocate;
    c->release=cfg->release;
    memory(d->physical,&c->memory);
#define LOAD(name) c->name=(PFN_vk##name)get(c->device,"vk" #name); \
    if (!c->name) { *error="vk" #name; goto fail; }
    RADV_FUNCTIONS(LOAD)
#undef LOAD
    VkExtent2D size={cfg->width,cfg->height};
    *error="FG resources";
    if (fg_create_sized(&e->generation,c,get,barriers,inventory,sizeof inventory/sizeof *inventory,
                        0,size,size) || !compact_create(&e->filter,&e->generation)) goto fail;
    if (layered && !radv_layers_create(&e->layers,&e->generation)) goto fail;
    e->layered=layered;
    *error=NULL;
    return e;
fail:
    if (c->denied) *error="FG memory budget";
    of_fg_destroy(e);
    return NULL;
}

static uint64_t required(const of_fsr_radv_device *d,const of_fg_config *cfg,int layered)
{
    const char *error;
    of_fg_context *e=create(d,cfg,1,layered,&error);
    if (!e) return 0;
    uint64_t bytes=e->vk.allocated;
    of_fg_destroy(e);
    return bytes;
}

uint64_t of_fg_required(const of_fsr_radv_device *d,const of_fg_config *cfg)
{ return required(d,cfg,0); }

uint64_t of_fg_required_layered(const of_fsr_radv_device *d,const of_fg_config *cfg)
{ return required(d,cfg,1); }

of_fg_context *of_fg_create_layered(const of_fsr_radv_device *d,const of_fg_config *cfg,const char **error)
{ return create(d,cfg,0,1,error); }

of_fg_context *of_fg_create_ex(const of_fsr_radv_device *d,const of_fg_config *cfg,const char **error)
{
    return create(d,cfg,0,0,error);
}

of_fg_context *of_fg_create(const of_fsr_radv_device *d,uint64_t budget,const char **error)
{
    of_fg_config cfg={.width=1920,.height=1080,.budget=budget};
    return of_fg_create_ex(d,&cfg,error);
}

static struct radv_resource external(VkImage image,VkImageView view,VkFormat format)
{
    return (struct radv_resource){.image=image,.view=view,.format=format,
                                  .type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
}

static void upload(struct generation *g,VkCommandBuffer cmd,VkImage src,unsigned slot)
{
    VkImageCopy region={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .extent={g->render.width,g->render.height,1}};
    g->copy(cmd,src,VK_IMAGE_LAYOUT_GENERAL,g->slots[slot].image,VK_IMAGE_LAYOUT_GENERAL,1,&region);
}

static int record(of_fg_context *e,VkCommandBuffer cmd,const of_fg_frame *f,
                  VkImageView background,VkImageView layer,int layered,
                 int *generated,const char **error)
{
    if (generated) *generated=0;
    if (!error) return 0;
    *error="FG frame";
    if (!e || layered!=e->layered || (layered && (!background || !layer)) || !cmd || !f || !generated || e->failed || e->generation.pending_id ||
        !f->front || !f->reactive_view || !f->output || !f->output_view ||
        f->output_view==f->front || f->output_view==f->reactive_view ||
        !isfinite(f->delta_seconds) || f->delta_seconds<=0 ||
        !isfinite(f->tan_half_fov) || f->tan_half_fov<=0 ||
        !isfinite(f->far_plane) || f->far_plane<=.05f ||
        !isfinite(f->jitter[0]) || !isfinite(f->jitter[1])) return 0;
    int borrow=e->vk.borrow_inputs;
    if (borrow) {
        if (!f->depth_view || !f->motion_view || !f->previous_depth_view ||
            f->output_view==f->depth_view || f->output_view==f->motion_view ||
            f->output_view==f->previous_depth_view) return 0;
    } else if (!f->depth || !f->motion || f->depth==f->motion ||
               f->output==f->depth || f->output==f->motion) return 0;

    struct generation *g=&e->generation;
    struct temporal_frame frame={.jitter={f->jitter[0],f->jitter[1]},.delta_seconds=f->delta_seconds,
        .near_plane=.05f,.far_plane=f->far_plane,.tan_half_fov=f->tan_half_fov,
        .pre_exposure=1,.exposure=1,.reset=!g->last_id || f->reset};
    /* Only owned images need initial transitions. Attach borrowed descriptors
     * afterwards, then detach even on a partial recording failure. */
    if (!g->last_id) fg_initialize(g,cmd);
    radv_dependency(g->flow.barriers,cmd);
    g->slots[FG_RESULT]=external(f->output,f->output_view,RADV_DISPLAY_COLOR);
    if (borrow) {
        g->slots[FG_DEPTH]=external(VK_NULL_HANDLE,f->depth_view,VK_FORMAT_R32_SFLOAT);
        g->slots[FG_MOTION]=external(VK_NULL_HANDLE,f->motion_view,VK_FORMAT_R32G32_SFLOAT);
        e->filter.depth=external(VK_NULL_HANDLE,f->previous_depth_view,VK_FORMAT_R32_SFLOAT);
    } else {
        upload(g,cmd,f->depth,FG_DEPTH);
        upload(g,cmd,f->motion,FG_MOTION);
    }
    struct fg_trace trace;
    int ok=compact_record(&e->filter,g,cmd,f->front,f->reactive_view,&frame) &&
           fg_record_frame(g,cmd,g->last_id+1,&frame,&trace);
    if (ok && trace.generated && layered) {
        e->layers.old_depth=e->filter.depth;
        ok=radv_layers_record(&e->layers,g,cmd,background,layer,f->front);
        e->layers.old_depth=(struct radv_resource){0};
    }
    g->slots[FG_RESULT]=(struct radv_resource){0};
    if (borrow) {
        g->slots[FG_DEPTH]=g->slots[FG_MOTION]=e->filter.depth=(struct radv_resource){0};
    }
    if (!ok) {
        e->failed=1;
        *error="FG recording failed; discard commands and recreate context";
        return 0;
    }
    radv_dependency(g->flow.barriers,cmd);
    *generated=!!trace.generated;
    *error=NULL;
    return 1;
}

int of_fg_record(of_fg_context *e,VkCommandBuffer cmd,const of_fg_frame *f,int *generated,const char **error)
{ return record(e,cmd,f,VK_NULL_HANDLE,VK_NULL_HANDLE,0,generated,error); }

int of_fg_record_layered(of_fg_context *e,VkCommandBuffer cmd,const of_fg_frame *f,
                         VkImageView background,VkImageView layer,int *generated,const char **error)
{ return record(e,cmd,f,background,layer,1,generated,error); }

int of_fg_pending_views(const of_fg_context *e,VkImageView *previous,VkImageView *current)
{
    if (!e || e->failed || !e->generation.pending_id || !previous || !current || previous==current) return 0;
    *previous=e->generation.reset?VK_NULL_HANDLE:e->generation.slots[FG_PREVIOUS].view;
    *current=e->generation.flow.resources[OF_COLOR].view;
    return 1;
}

int of_fg_complete(of_fg_context *e)
{
    if (!e || e->failed || !e->generation.pending_id) return 0;
    fg_commit(&e->generation);
    if (!e->vk.borrow_inputs) {
        /* Rotate depth after the fence instead of copying it a second time. */
        struct radv_resource tmp=e->filter.depth;
        e->filter.depth=e->generation.slots[FG_DEPTH];
        e->generation.slots[FG_DEPTH]=tmp;
    }
    return 1;
}
