#ifndef OPENFRAME_RAGE42_H
#define OPENFRAME_RAGE42_H
#include "../lab34/stream.h"
#include "../ogm/ogm.h"

/* One renderer-owned final attachment and an independent packed slot.
 * Keep both alive until retire or drain. The already displayed seed
 * needs no command buffer. Later frames supply a recording buffer. */
typedef struct {
    ogm_image image;
    const struct radv_resource *packed;
    VkCommandBuffer cmd;
    const struct radv_resource *mid;
    const struct final_surface *fixed_hud;
} rage42_frame;

typedef struct {
    x2_provider owner;
    int (*next)(void *,rage42_frame *);
    void (*retire)(void *,uint64_t,uint64_t);
} rage42_source;

int rage42_serve(int app,const rage42_source *source,unsigned *pairs);
#endif
