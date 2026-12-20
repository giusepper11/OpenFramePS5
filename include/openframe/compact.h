#ifndef OPENFRAME_COMPACT_H
#define OPENFRAME_COMPACT_H
#include <stdio.h>
#include <stdint.h>
#include <vulkan/vulkan_core.h>
#include "compact_hud.h"
#ifdef __cplusplus
extern "C" {
#endif
struct of_fsr_radv_device;
typedef struct of_compact of_compact;
#define OF_COMPACT_LIMIT (256ull<<20)
typedef struct {
    VkImage color, depth, motion, reactive, composition;
    VkImageView background, layer, front, reactive_view;
} of_compact_inputs;

typedef struct {
    of_compact_inputs inputs;
    float jitter[2], delta_seconds, tan_half_fov, far_plane;
    unsigned slot; /* First available slot in [0,3]. Also reserve its successor. */
    int generate, reset, layers, hold;
    const struct radv_hud *hud;
} of_compact_frame;
typedef struct {
    const uint32_t *real, *generated; /* Borrowed tiled BGRA8. NULL midpoint on reset. */
} of_compact_result;
typedef struct {
    uint64_t limit, peak, denied, remaining;
    unsigned handles;
} of_compact_trial;

/* Define OF_ENABLE_RADV and include openframe/fsr31.h for the device descriptor.
 * Caller owns device and four contiguous 32 MiB display slots until destroy. */
of_compact *of_compact_create(const struct of_fsr_radv_device *, const char **error);
void of_compact_destroy(of_compact *);
int of_compact_import_display(of_compact *, void *base);
void of_compact_jitter(unsigned phase, float out[2]);
/* Synchronous. Borrowed GENERAL inputs, 1920x1080, near plane 0.05.
 * On submission failure destroy the context. The caller schedules display flips. */
int of_compact_dispatch(of_compact *, const of_compact_frame *, of_compact_result *, const char **error);
uint64_t of_compact_live(const of_compact *);
uint64_t of_compact_peak(const of_compact *);
int of_compact_us(const of_compact *, unsigned *prepare, unsigned *generate, unsigned *output);
int of_compact_budget_trial(const struct of_fsr_radv_device *, uint64_t, of_compact_trial *);
void of_compact_profile_reset(of_compact *);
int of_compact_profile_dump(of_compact *, FILE *);
#ifdef __cplusplus
}
#endif
#endif
