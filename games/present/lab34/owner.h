#ifndef PRESENT_LAB34_OWNER_H
#define PRESENT_LAB34_OWNER_H

#include "../lab.h"
#include "../ngp.h"

/* One serialized, owner-local NGP executor. Never send these objects
 * across processes. The owner retains all resources through retirement. */
typedef struct {
    VkDevice device;
    uint64_t session, sequence, tag, pairs;
    enum { X2_IDLE, X2_RECORDED, X2_MID, X2_REAL } stage;
} x2_owner;

static inline int x2_record(x2_owner *o,VkCommandBuffer cmd,
                            const struct final_surface *a,const struct final_surface *b,
                            VkDevice device,const struct radv_resource *dst)
{
    if (!o || o->stage!=X2_IDLE) return 0;
    if (!cmd || !device || device!=o->device || !ngp_adjacent(a,b) ||
        !ngp_usable(a,device) || !ngp_usable(b,device) ||
        (o->session && (a->session!=o->session || a->sequence!=o->sequence)) ||
        !dst || dst->type!=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
        dst->size<LAB_WORDS*4 || !dst->buffer || a->resource->buffer==b->resource->buffer ||
        dst->buffer==a->resource->buffer || dst->buffer==b->resource->buffer ||
        ngp_record(cmd,a,b,dst)) {
        ngp_reset();
        return 0;
    }
    o->session=b->session;
    o->sequence=b->sequence;
    o->stage=X2_RECORDED;
    return 1;
}

/* Call only after the owner has waited for the submission fence. */
static inline int x2_completed(x2_owner *o)
{
    if (!o || o->stage!=X2_RECORDED || ngp_complete()) return 0;
    o->stage=X2_MID;
    return 1;
}

/* The owner supplies actual confirmations for this pair, not projected
 * presentation times or unrelated display counters. */
static inline int x2_displayed(x2_owner *o,uint64_t session,uint64_t sequence,
                               int kind,uint64_t tag)
{
    if (!o || !session || session!=o->session || sequence!=o->sequence || tag<=o->tag)
        return 0;
    if (o->stage==X2_MID && kind==MID) o->stage=X2_REAL;
    else if (o->stage==X2_REAL && kind==REAL) {
        o->stage=X2_IDLE;
        o->pairs++;
    } else return 0;
    o->tag=tag;
    return 1;
}
#endif
