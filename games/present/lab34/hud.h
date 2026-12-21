#ifndef LAB34_HUD_H
#define LAB34_HUD_H
#include "provider.h"

static inline int valid_hud(const x2_pair *pair)
{
    const struct final_surface *h=pair->fixed_hud;
    if (!h) return 1;
    return ngp_usable(h,pair->device) && h->width==LAB_W && h->height==LAB_H &&
           h->session==pair->b.session && h->sequence==pair->b.sequence &&
           pair->mid && pair->a.resource && pair->b.resource &&
           h->resource->buffer!=pair->mid->buffer &&
           h->resource->buffer!=pair->a.resource->buffer &&
           h->resource->buffer!=pair->b.resource->buffer;
}

int record_hud(x2_provider *p,struct radv_pass *pass,const x2_pair *pair);
#endif
