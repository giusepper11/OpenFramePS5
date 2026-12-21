#ifndef OPENFRAME_OGM_H
#define OPENFRAME_OGM_H
#include "../ngp.h"
#include "../lab.h"
#include "motion.h"
#include <openframe/generation.h>

/* One serialized queue. The owner resolves MSAA and makes mip 0, layer 0
 * readable in TRANSFER_SRC_OPTIMAL before calling. No queue transfer here. */
typedef struct {
    VkDevice device;
    VkImage image;
    VkExtent3D extent;
    VkFormat format;
    VkImageUsageFlags usage;
    VkImageLayout layout;
    VkSampleCountFlagBits samples;
    uint64_t session,sequence;
} ogm_image;

typedef struct {
    VkDevice device;
    PFN_vkCmdCopyImageToBuffer copy;
    PFN_vkCmdPipelineBarrier barrier;
} ogm_adapter;

/* The packed endpoint is private scratch (TRANSFER_DST | STORAGE).
 * Its ready bit describes ordering within cmd, not host completion. */
static inline int ogm_copy(const ogm_adapter *a,VkCommandBuffer cmd,const ogm_image *src,
                           const struct final_surface *dst,int publish)
{
    if (!a || !cmd || !a->copy || !a->barrier || !src || !src->image ||
        !ngp_usable(dst,a->device) || src->device!=a->device ||
        src->extent.width!=dst->width || src->extent.height!=dst->height ||
        src->extent.depth!=1 || src->format!=dst->format ||
        !(src->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT) ||
        src->layout!=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL ||
        src->samples!=VK_SAMPLE_COUNT_1_BIT ||
        src->session!=dst->session || src->sequence!=dst->sequence) return 0;
    VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                              .imageExtent=src->extent};
    a->copy(cmd,src->image,src->layout,dst->resource->buffer,1,&region);
    VkMemoryBarrier visible={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask=publish?VK_ACCESS_HOST_READ_BIT:VK_ACCESS_SHADER_READ_BIT};
    a->barrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,
               publish?VK_PIPELINE_STAGE_HOST_BIT:VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
               0,1,&visible,0,NULL,0,NULL);
    return 1;
}

static inline int ogm_capture(const ogm_adapter *a,VkCommandBuffer cmd,const ogm_image *src,
                              const struct final_surface *dst)
{
    return ogm_copy(a,cmd,src,dst,0);
}

/* Publish only after the producer fence and host visibility operation.
 * The second device imports the storage independently. */
static inline int ogm_publish(const ogm_adapter *a,VkCommandBuffer cmd,const ogm_image *src,
                              const struct final_surface *dst)
{
    return ogm_copy(a,cmd,src,dst,1);
}

/* Record before submission. of_generation_finish retires the lease at
 * the submission fence. Discard the recording on any failure. */
static inline int ogm_pair(const of_generation *g,VkDevice device,
                           const struct final_surface *prev,const struct final_surface *next,
                           const struct radv_resource *mid)
{
    if (!g || g->stage!=OF_GEN_RECORD || !ngp_adjacent(prev,next) ||
        g->session!=prev->session || g->sequence!=prev->sequence ||
        !ngp_usable(prev,device) || !ngp_usable(next,device) ||
        !mid || !mid->buffer || mid->size<LAB_WORDS*4 || mid->type!=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ||
        prev->resource->buffer==next->resource->buffer ||
        prev->resource->buffer==mid->buffer || next->resource->buffer==mid->buffer) return 0;
    return 1;
}

static inline int ogm_record(of_generation *g,const ogm_adapter *a,VkCommandBuffer cmd,
                             const struct final_surface *prev,const struct final_surface *next,
                             const ogm_image *image,const struct radv_resource *mid)
{
    return a && ogm_pair(g,a->device,prev,next,mid) && ogm_capture(a,cmd,image,next) &&
           of_generation_record(g,cmd,prev,next,mid);
}

static inline int ogm_imported(of_generation *g,VkDevice device,VkCommandBuffer cmd,
                               const struct final_surface *prev,const struct final_surface *next,
                               const struct radv_resource *mid)
{
    return cmd && ogm_pair(g,device,prev,next,mid) && of_generation_record(g,cmd,prev,next,mid);
}

/* Only after a confirmed display event. A real endpoint must follow
 * its generated midpoint. Delay is relative to the confirmed midpoint. */
static inline int ogm_presented(of_generation *g,uint64_t session,uint64_t sequence,
                                int midpoint,unsigned work,uint64_t prior,uint64_t elapsed,
                                unsigned *delay)
{
    if (!g || !delay || g->session!=session || !elapsed) return 0;
    *delay=0;
    if (!midpoint) return g->stage==OF_GEN_REAL && g->confirmed<g->midpoints &&
                          of_generation_real(g,sequence);
    *delay=of_generation_midpoint(g,sequence,work,prior,elapsed);
    return *delay!=0;
}
#endif
