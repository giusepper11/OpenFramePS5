#ifndef OPENFRAME_FG_VULKAN_H
#define OPENFRAME_FG_VULKAN_H
#include "fg.h"
#ifndef OF_ENABLE_RADV
#error "Define OF_ENABLE_RADV before including OpenFrame Vulkan headers"
#endif
#include "fsr31.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t width, height; /* 1920x1080 or 1280x720 */
    int borrow_inputs;
    uint64_t budget;
    /* Optional pair for device memory suballocation. Images are optimal tiled.
     * Supply the selected memory type and a suitably aligned binding offset. */
    void *user;
    VkResult (*allocate)(void *, const VkMemoryRequirements *, uint32_t type,
                         int image, VkDeviceMemory *, VkDeviceSize *offset);
    void (*release)(void *, VkDeviceMemory, VkDeviceSize offset);
} of_fg_config;

typedef struct {
    VkImage depth, motion, output;
    VkImageView front, reactive_view, output_view;
    float jitter[2], delta_seconds, tan_half_fov, far_plane;
    int reset;
    VkImageView depth_view, motion_view, previous_depth_view;
} of_fg_frame;

/* Query the sum of device memory requirements without allocating backing memory.
 * Ignores config.budget. Zero indicates failure. */
uint64_t of_fg_required(const of_fsr_radv_device *, const of_fg_config *);
of_fg_context *of_fg_create_ex(const of_fsr_radv_device *, const of_fg_config *, const char **error);
/* Default profile uses 1080p and copies depth and motion on GPU. */
of_fg_context *of_fg_create(const of_fsr_radv_device *, uint64_t budget, const char **error);
/* Borrowed-input variant with two extra R32_UINT correction maps. */
uint64_t of_fg_required_layered(const of_fsr_radv_device *, const of_fg_config *);
of_fg_context *of_fg_create_layered(const of_fsr_radv_device *, const of_fg_config *, const char **);
int of_fg_record_layered(of_fg_context *, VkCommandBuffer, const of_fg_frame *,
                         VkImageView background, VkImageView layer, int *generated, const char **error);
/* Read-only RGBA16F storage views in GENERAL for subsequent commands in
 * this recording. Previous is NULL on reset. Valid only until completion. */
int of_fg_pending_views(const of_fg_context *, VkImageView *previous,VkImageView *current);

/* Record once into a primary command buffer outside render passes. All images
 * use GENERAL. The host submits once and confirms retirement with of_fg_complete.
 * A successful first or reset frame has generated=0 and no usable output. */
int of_fg_record(of_fg_context *, VkCommandBuffer, const of_fg_frame *, int *generated,
                 const char **error);
#ifdef __cplusplus
}
#endif
#endif
