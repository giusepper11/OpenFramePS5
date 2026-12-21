#ifndef LAB_GPU_H
#define LAB_GPU_H
#include "lab.h"

/* One device and one synchronous compute submission at a time.
 * Zero indicates success. Errors identify the failed GPU setup/submit line. */
#if defined(LAB_BRIDGE) && (defined(LAB_HOST) || defined(LAB_IMPORT6))
int gpu_import_history(void *pages,unsigned stride);
#endif
int gpu_open(void);
#if defined(LAB_GPU7) && defined(BR_PRODUCER)
struct gpu_probe { int clock,pipeline; unsigned heaps,types,visible; };
void gpu_probe_info(struct gpu_probe *info);
#endif
int gpu_attach(void *base,unsigned stride,unsigned count);
int gpu_source(unsigned scene,unsigned id);
#if defined(LAB_HOST) || (defined(LAB_GPU7) && defined(BR_PRODUCER)) || (defined(LAB_VIEWER) && !defined(LAB_NGP))
uint32_t *gpu_history(unsigned index);
#endif
#ifdef LAB_NGP
const uint32_t *gpu_summary(void);
#endif
#ifdef LAB_GEN20
#include <openframe/generation.h>
of_generation *gpu_generation(void);
uint64_t gpu_session(void);
#endif
#ifdef LAB_GPU19
uint64_t gpu_completed(void);
uint64_t gpu_seeded(void);
#endif
int gpu_render(const lab_frame *frame);
void gpu_detach(void);
void gpu_close(void);
#endif
