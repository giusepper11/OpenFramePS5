#ifndef OPENFRAME_PRESENT_HANDOFF_H
#define OPENFRAME_PRESENT_HANDOFF_H
#include <stdint.h>

/* Owner-local bookkeeping only. The caller serializes access and reports
 * events after observing the actual GPU fence and display confirmation. */
enum handoff_state { HANDOFF_FREE, HANDOFF_GPU, HANDOFF_READY,
                     HANDOFF_QUEUED, HANDOFF_DISPLAYED };
typedef struct {
    enum handoff_state slot[4];
    unsigned count, pending, displayed;
    uint64_t tag, last_tag;
} handoff;

static inline int handoff_init(handoff *h,unsigned count)
{
    if (!h || count<2 || count>4) return 0;
    *h=(handoff){.count=count,.pending=count,.displayed=count};
    return 1;
}

static inline int handoff_begin(handoff *h,unsigned slot)
{
    if (!h || slot>=h->count || h->slot[slot]!=HANDOFF_FREE) return 0;
    h->slot[slot]=HANDOFF_GPU;
    return 1;
}

/* Invoke only after a successful wait for the submission fence. */
static inline int handoff_gpu_complete(handoff *h,unsigned slot)
{
    if (!h || slot>=h->count || h->slot[slot]!=HANDOFF_GPU) return 0;
    h->slot[slot]=HANDOFF_READY;
    return 1;
}

static inline int handoff_queue(handoff *h,unsigned slot,uint64_t tag)
{
    if (!h || slot>=h->count || h->pending!=h->count ||
        h->slot[slot]!=HANDOFF_READY || !tag || tag<=h->last_tag) return 0;
    h->slot[slot]=HANDOFF_QUEUED;
    h->pending=slot;
    h->tag=tag;
    return 1;
}

/* The old scanout slot remains leased until the new flip is confirmed. */
static inline int handoff_confirm(handoff *h,uint64_t tag)
{
    if (!h || h->pending>=h->count || !tag || tag!=h->tag ||
        h->slot[h->pending]!=HANDOFF_QUEUED) return 0;
    if (h->displayed<h->count) h->slot[h->displayed]=HANDOFF_FREE;
    h->displayed=h->pending;
    h->slot[h->displayed]=HANDOFF_DISPLAYED;
    h->pending=h->count;
    h->last_tag=tag;
    h->tag=0;
    return 1;
}
#endif
