#define VK_NO_PROTOTYPES
#include "rage.h"

typedef struct {
    rage42_source source;
    ogm_adapter adapter;
    ogm_image seed;
    struct final_surface previous;
    VkImage held;
} session42;

static int next(void *user,x2_frame *out)
{
    session42 *s=user;
    rage42_frame f={0};
    int rc=s->source.next(s->source.owner.user,&f);
    if (rc!=1) return rc;
    const ogm_image *i=&f.image;
    struct final_surface color={i->device,f.packed,i->session,i->sequence,
        i->extent.width,i->extent.height,i->extent.width*4,i->format,1};
    if (!ngp_usable(&color,s->adapter.device) || !i->image || i->image==s->held)
        return -1;
    if (!s->held) {
        s->seed=*i;
    } else {
        if (!ngp_adjacent(&s->previous,&color) ||
            color.resource->buffer==s->previous.resource->buffer || !f.mid ||
            f.mid->buffer==color.resource->buffer ||
            f.mid->buffer==s->previous.resource->buffer) return -1;
        /* Capture the displayed seed once, in the first pair submission.
         * The newer packed endpoint survives as history for the next pair. */
        if (s->seed.image && !ogm_capture(&s->adapter,f.cmd,&s->seed,&s->previous)) return -1;
        s->seed.image=VK_NULL_HANDLE;
        if (!ogm_capture(&s->adapter,f.cmd,i,&color)) return -1;
    }
    s->previous=color;
    s->held=i->image;
    *out=(x2_frame){color,f.cmd,f.mid,f.fixed_hud};
    return 1;
}

static void retire(void *user,uint64_t session,uint64_t sequence)
{
    session42 *s=user;
    s->source.retire(s->source.owner.user,session,sequence);
}

static int submit(void *user,const x2_pair *pair)
{
    x2_provider *p=&((session42 *)user)->source.owner;
    return p->submit_and_wait(p->user,pair);
}

static uint64_t present(void *user,const x2_pair *pair,int kind)
{
    x2_provider *p=&((session42 *)user)->source.owner;
    return p->present_and_wait(p->user,pair,kind);
}

static int drain(void *user)
{
    x2_provider *p=&((session42 *)user)->source.owner;
    return p->drain(p->user);
}

static void release(void *user)
{
    x2_provider *p=&((session42 *)user)->source.owner;
    p->close(p->user);
}

int rage42_serve(int app,const rage42_source *source,unsigned *pairs)
{
    if (!pairs) return LAB34_PROTOCOL;
    *pairs=0;
    if (!source || !source->next || !source->retire || !lab34_target(app)) return LAB34_PROTOCOL;
    const x2_provider *p=&source->owner;
    if (!p->context || !p->context->device || !p->resolve || !p->submit_and_wait ||
        !p->present_and_wait || !p->drain || !p->close) return LAB34_PROTOCOL;
    VkDevice d=p->context->device;
    session42 s={.source=*source,.adapter={d,
        (PFN_vkCmdCopyImageToBuffer)p->resolve(d,"vkCmdCopyImageToBuffer"),
        (PFN_vkCmdPipelineBarrier)p->resolve(d,"vkCmdPipelineBarrier")}};
    if (!s.adapter.copy || !s.adapter.barrier) return LAB34_PROTOCOL;
    x2_stream stream={.owner={&s,p->context,p->resolve,NULL,submit,present,drain,release},
                      .next=next,.retire=retire};
    return lab34_serve(app,&stream,pairs);
}
