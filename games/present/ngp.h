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
static inline int ngp_adjacent(const struct final_surface *a,const struct final_surface *b)
{
    return a && b && a->session && a->session==b->session &&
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
