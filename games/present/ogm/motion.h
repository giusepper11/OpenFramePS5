#ifndef OPENFRAME_OGM_MOTION_H
#define OPENFRAME_OGM_MOTION_H
#include <stdint.h>
#include <stddef.h>

/* Optional CPU-side preparation for the Lab 34 fixed HUD pass.
 * Signed displacement in sixteenths of a pixel, one vector per HUD
 * pixel. Without vectors, the caller must classify static pixels. */
typedef struct { int16_t x,y; } ogm_motion;
static inline void ogm_mask(uint32_t *layer,const ogm_motion *motion,size_t count)
{
    for (size_t i=0;i<count;i++)
        if ((layer[i]>>24)!=255 || (motion && (motion[i].x || motion[i].y)))
            layer[i]=0;
}
#endif
