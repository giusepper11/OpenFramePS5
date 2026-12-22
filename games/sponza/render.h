#ifndef SP_RENDER_H
#define SP_RENDER_H

#include "scene.h"
#include <vulkan/vulkan_core.h>

typedef struct sp_renderer sp_renderer;
#ifdef SP_HANGAR
void hg_frame(sp_renderer *,const float eye[3],unsigned profile,unsigned current,unsigned previous);
#endif
#if defined(SP_COMPACT_PAIR) && !defined(SP_EMBEDDED)
#include <openframe/compact.h>
typedef of_compact_inputs sp_inputs;
#else
typedef struct {
    VkImage color, depth, motion, reactive, composition;
    /* Storage views in GENERAL. Background RGB and rear coverage,
     * background motion XY, depth Z and front opacity W, final linear RGBA. */
    VkImageView background, layer, front;
#ifdef SP_COMPACT_STABLE
    VkImageView reactive_view;
#ifdef SP_EMBEDDED
    VkImageView depth_view,motion_view,previous_depth;
    uint64_t extra_bytes;
    VkCommandBuffer draw; /* Submit once with FG before the next draw. */
#endif
#endif
} sp_inputs;
#endif
struct of_fsr_radv_device;
int sp_device(sp_renderer *, struct of_fsr_radv_device *);
#ifdef LAB_VIEWER
#ifdef LAB_ASYNC69
VkCommandBuffer sp_record_direct(sp_renderer *,const float vp[16],unsigned slot,const char **error);
#elif defined(LAB_LIVE41)
/* Record a finished attachment into a producer-owned shared slot. */
struct final_surface;
VkCommandBuffer sp_record_live(sp_renderer *,const float vp[16],
                               const struct final_surface *,const char **error);
#else
/* Record a tightly packed copy of attachment zero. Submit and retire this
 * command buffer before another draw, resize or renderer destruction. */
VkCommandBuffer sp_record_final(sp_renderer *,const float vp[16],VkBuffer dst,
                                VkDeviceSize bytes,const char **error);
#endif
#endif

/* One synchronous renderer. Input data can be released after creation.
 * Pass a writable error pointer. Pixel data lasts until the next call. */
sp_renderer *sp_create(const sp_scene *scene, unsigned width, unsigned height, const char **error);
/* Select a viewport up to the initially allocated width and height.
 * A successful change requires the caller to reset temporal history. */
int sp_resize(sp_renderer *renderer, unsigned width, unsigned height);
/* Anchor two moving objects to the original world-space camera pose (0..5).
 * Use equal times on a history reset. Disabled by default. */
void sp_objects(sp_renderer *r, int enabled, unsigned pose, float seconds, float previous_seconds);
/* Unsupported devices retain open slots in place of the glass panes. */
int sp_glass(const sp_renderer *r);
int sp_import_supported(const sp_renderer *r);
const uint32_t *sp_draw(sp_renderer *renderer, const float view_projection[16], const char **error);
/* Both matrices are unjittered. Offset in render pixels, positive right/down.
 * Returned GENERAL images support transfer reads until the next draw. */
const uint32_t *sp_draw_inputs(sp_renderer *, const float vp[16], const float previous[16],
                               float jitter_x, float jitter_y, sp_inputs *, const char **error);
/* Submit the same draw without copying the SDR attachment to host memory.
 * Use sp_draw instead when no effect is available to read the inputs. */
int sp_draw_gpu(sp_renderer *, const float vp[16], const float previous[16],
                float jitter_x, float jitter_y, sp_inputs *, const char **error);
void sp_destroy(sp_renderer *renderer);

#endif
