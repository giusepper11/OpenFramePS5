#ifndef PRESENT_NGP_H
#define PRESENT_NGP_H
#include "pass.h"

/* Single synchronous presenter. All descriptors retire with its fence. */
int ngp_open(struct radv_context *context,PFN_vkGetDeviceProcAddr get);
void ngp_reset(void);
void ngp_close(void);

/* Owner-local view, valid from the producer fence until the presenter
 * fence. Never serialize device handles or pointers across processes. */
struct final_surface {
    VkDevice device;
    const struct radv_resource *resource;
    uint64_t session,sequence;
    unsigned width,height,pitch;
    VkFormat format;
    int ready;
};
/* Packed SDR only. A large allocation does not imply a UHD view. */
static inline int ngp_usable(const struct final_surface *s,VkDevice device)
{
    return s && s->ready && s->session && device && s->device==device &&
        ((s->width==1920 && s->height==1080) || (s->width==3840 && s->height==2160)) &&
        s->pitch==s->width*4 && s->format==VK_FORMAT_B8G8R8A8_SRGB &&
        s->resource && s->resource->type==VK_DESCRIPTOR_TYPE_STORAGE_BUFFER &&
        s->resource->size>=s->pitch*s->height && s->resource->buffer;
}
static inline int ngp_adjacent(const struct final_surface *a,const struct final_surface *b)
{
    return a && b && a->session && a->session==b->session &&
           a->width==b->width && a->height==b->height &&
           a->sequence!=UINT64_MAX && b->sequence==a->sequence+1;
}
/* Call only after a successful submission and fence wait. */
int ngp_complete(void);
int ngp_record(VkCommandBuffer cmd,const struct final_surface *a,
               const struct final_surface *b,const struct radv_resource *destination);
#ifdef LAB_HOST
const uint32_t *ngp_pixels(void);
#endif
#endif
