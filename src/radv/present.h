#ifndef OPENFRAME_RADV_PRESENT_H
#define OPENFRAME_RADV_PRESENT_H
#include "pass.h"
#include "hud.h"

/* PS5 VideoOut, 3840x2160 SDR BGRA8, tiling 0. The viewer owns the
 * registered CPU/GPU direct memory and the flip queue. */
enum { RADV_PRESENT_SLOTS=4, RADV_PRESENT_STRIDE=32*1024*1024 };
#ifdef SP_COMPACT
enum { RADV_PRESENT_W=1920, RADV_PRESENT_H=1080 };
#else
enum { RADV_PRESENT_W=3840, RADV_PRESENT_H=2160 };
#endif
struct radv_present {
    struct radv_context *context;
    struct radv_resource buffers[RADV_PRESENT_SLOTS];
    VkDescriptorSet sets[RADV_PRESENT_SLOTS];
    struct radv_pass pass;
    struct radv_resource hud;
    PFN_vkCmdUpdateBuffer update;
    int hud_set;
#ifdef SP_COMPACT_STABLE
    int midpoint;
#endif
    PFN_vkCmdBindPipeline pipeline;
    PFN_vkCmdBindDescriptorSets bind;
    PFN_vkCmdDispatch dispatch;
    PFN_vkCmdPipelineBarrier barrier;
};

/* Requires VK_EXT_external_memory_host enabled and four contiguous slots.
 * Initialize empty storage. Returns zero on failure, with no imports held. */
int radv_present_init(struct radv_present *p, struct radv_context *c,
                      PFN_vkGetDeviceProcAddr get, void *base);
/* Call once before the first slot of a pair. Both slots share this snapshot.
 * Retire any previous submission before updating. NULL hides the overlay. */
int radv_present_hud(struct radv_present *p,VkCommandBuffer cmd,const struct radv_hud *hud);
/* The midpoint flag applies only to the next slot, never the real endpoint. */
int radv_present_pair_hud(struct radv_present *p,VkCommandBuffer cmd,
                          const struct radv_hud *hud,int midpoint);
/* Input is a linear-light RADV_DISPLAY_COLOR storage image in GENERAL,
 * RADV_PRESENT_W x RADV_PRESENT_H. Compact resolves 2x before the HUD.
 * Record only
 * once per free slot, never while scanned out or queued. Retire GPU work
 * before submitting a flip, reusing the slot or destroying imports. */
int radv_present_record(struct radv_present *p, VkCommandBuffer cmd,
                        const struct radv_resource *src, unsigned slot);
#ifdef SP_COMPACT_GUARD
/* Borrow the adjacent real endpoints before FG history rotates. With
 * SP_COMPACT_PAIR a midpoint submission also owns the next free slot
 * modulo RADV_PRESENT_SLOTS and writes the real frame there. */
int radv_present_record_pair(struct radv_present *p, VkCommandBuffer cmd,
                             const struct radv_resource *src, unsigned slot,
                             const struct radv_resource *previous,
                             const struct radv_resource *current);
#endif
void radv_present_destroy(struct radv_present *p);
#endif
