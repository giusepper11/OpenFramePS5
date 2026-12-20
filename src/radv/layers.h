#ifndef OPENFRAME_RADV_LAYERS_H
#define OPENFRAME_RADV_LAYERS_H
#include "generation.h"

/* Optional synchronous midpoint correction for external forward-depth FG
 * at 2x. Initialize old_depth alongside FG_DEPTH and exchange those resources
 * after every completed real FG input, including resets. */
struct radv_layers {
    struct radv_pass map, pass;
    struct radv_resource old_depth, near_map, far_map;
};

int radv_layers_create(struct radv_layers *l, struct generation *g);
void radv_layers_destroy(struct radv_layers *l, struct generation *g);

/* Record after a generated frame, before readback. Borrow three storage
 * views in GENERAL covering at least the render extent, origin (0,0).
 * background RGBA16F: linear RGB before the front layer, A tags moving
 * rear surfaces. layer RGBA32F: background velocity to previous (pixels),
 * forward depth, front opacity. front RGBA32F: composited linear RGB.
 * FG_MOTION gives front velocity where opacity is positive. */
int radv_layers_record(struct radv_layers *l, struct generation *g, VkCommandBuffer cmd,
                       VkImageView background, VkImageView layer, VkImageView front);
#endif
