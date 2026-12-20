#ifndef SP_EFFECTS_H
#define SP_EFFECTS_H
#ifndef OF_ENABLE_RADV
#define OF_ENABLE_RADV
#endif
#include <openframe/fsr31.h>
#include "render.h"

typedef struct sp_effects sp_effects;
#if defined(SP_COMPACT_PAIR) && !defined(SP_EMBEDDED)
#define sp_compact_jitter of_compact_jitter
#elif defined(SP_COMPACT_STABLE)
static inline void sp_compact_jitter(unsigned phase,float out[2])
{
    static const float offsets[4][2]={{-.25f,-.25f},{.25f,.25f},{.25f,-.25f},{-.25f,.25f}};
    out[0]=offsets[phase%4][0];
    out[1]=offsets[phase%4][1];
}
#endif
#ifdef SP_BUDGET
#if defined(SP_COMPACT_PAIR) && !defined(SP_EMBEDDED)
typedef of_compact_trial sp_trial;
#else
typedef struct {
    uint64_t limit, peak, denied, remaining;
    unsigned handles;
} sp_trial;
#endif
/* Construction only. Returns 1 for fit, 0 for a clean rejection, -1 on failure. */
int sp_budget_trial(const of_fsr_radv_device *, uint64_t limit, sp_trial *);
#endif
#ifdef SP_PROFILE
#include <stdio.h>
/* Start a section and stop it with a TSV dump after submission completion. */
void sp_profile_reset(sp_effects *e);
int sp_profile_dump(sp_effects *e, FILE *f);
#ifdef SP_SCRATCH_CONTROL
void sp_separate_output(sp_effects *e, int separate);
#endif
#endif
/* Four registered VideoOut slots. Keep the backing store alive until destroy.
 * Direct results point to tiled slots. Probe mode also returns linear readbacks. */
int sp_import_display(sp_effects *e, void *base);
struct radv_hud;
void sp_output(sp_effects *e, int direct, unsigned slot, int hold, int probe,
               const struct radv_hud *hud);
sp_effects *sp_effects_create(const of_fsr_radv_device *d, const char **error);
/* Toggle midpoint disocclusion correction for matched controls. Default on. */
void sp_effects_control(sp_effects *e, int enable);
/* Live and lifetime high-water bytes for owned effect images and buffers.
 * Excludes geometry, imported display storage, driver and pipeline internals.
 * Output and correction controls take effect at the next run. */
uint64_t sp_effects_live(const sp_effects *e);
uint64_t sp_effects_peak(const sp_effects *e);
/* GPU intervals for the last successful call, in microseconds. The first
 * includes input copies, reconstruction and RCAS or the bypass conversion.
 * Returns zero if timestamp queries are unavailable. */
int sp_effects_us(const sp_effects *e, unsigned *up, unsigned *fg, unsigned *readback);
/* 1920x1080 linear inputs in GENERAL, unjittered motion in render pixels.
 * Borrow 3840x2160 BGRA8 outputs until the next call. No midpoint after reset.
 * Destroy the context after an error. */
int sp_effects_run(sp_effects *e, const sp_inputs *inputs, int fsr, int fg, int reset,
                   const float jitter[2], float delta_seconds, float tan_half_fov,
                   const uint32_t **real, const uint32_t **generated, const char **error);
void sp_effects_destroy(sp_effects *e);
/* Native input is 3840x2160 and cannot use FG. RCAS levels 0..3 correspond
 * to off, 25%, 50%, 75% and apply only to FSR and Native AA. */
int sp_effects_run_ex(sp_effects *e, const sp_inputs *inputs, int fsr, int fg, int reset,
                      int native, unsigned sharpness, const float jitter[2],
                      float delta_seconds, float tan_half_fov,
                      const uint32_t **real, const uint32_t **generated, const char **error);
#endif
