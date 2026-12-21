#ifndef OPENFRAME_GENERATION_VULKAN_H
#define OPENFRAME_GENERATION_VULKAN_H

#include "generation.h"
#include <vulkan/vulkan_core.h>

/* Local, zero-offset storage buffers. The caller guarantees synchronization
 * and disjoint backing allocations, including across different handles. */
typedef struct {
    VkDevice device;
    VkBuffer buffer;
    VkDeviceSize bytes;
    VkFormat format;
    uint32_t width, height, pitch;
    uint64_t session, sequence;
    int ready;
} of_vk_source;

typedef struct {
    VkDevice device;
    VkBuffer buffer;
    VkDeviceSize bytes;
} of_vk_target;

/* Describe the backend's linear BGRA8 inputs and required output capacity.
 * The backend defines the output layout (for example tiled scanout). */
typedef struct {
    VkDevice device;
    uint32_t width, height;
    VkDeviceSize target_bytes;
} of_vk_generation;

static inline int of_vk_source_valid(const of_vk_generation *v, const of_vk_source *src)
{
    return v && v->device && v->width && v->height && v->width <= UINT32_MAX / 4 &&
           src && src->ready && src->device == v->device && src->buffer &&
           src->format == VK_FORMAT_B8G8R8A8_SRGB && src->width == v->width &&
           src->height == v->height && src->pitch == 4 * v->width &&
           src->bytes >= (VkDeviceSize)src->pitch * src->height;
}

/* The record callback receives two of_vk_source descriptors and one
 * of_vk_target, borrowed for this call. Submit and finish separately. */
static inline int of_vk_generation_record(of_generation *s, const of_vk_generation *v,
                                          VkCommandBuffer cmd, const of_vk_source *a,
                                          const of_vk_source *b, const of_vk_target *dst)
{
    if (!s || s->stage != OF_GEN_RECORD || !cmd || !of_vk_source_valid(v, a) ||
        !of_vk_source_valid(v, b) || !dst || !dst->buffer || dst->device != v->device ||
        !v->target_bytes || dst->bytes < v->target_bytes || a->session != s->session ||
        b->session != s->session || a->sequence != s->sequence ||
        b->sequence != s->sequence + 1 || a->buffer == b->buffer ||
        a->buffer == dst->buffer || b->buffer == dst->buffer) return 0;
    return of_generation_record(s, cmd, a, b, dst);
}
#endif
