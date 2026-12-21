#ifndef OPENFRAME_STAGE43_H
#define OPENFRAME_STAGE43_H
#include "surface.h"
#include "../ogm/ogm.h"
#include <string.h>

/* Copy into a free mapped OGM slot. Flush noncoherent writes before
 * GPU use. The shared lease can end immediately after the CPU copy. */
static inline int of43_stage(of43_stream *s,VkDevice device,const struct final_surface *dst,
                             void *mapped,size_t capacity)
{
    if (!s || !mapped || capacity<OF43_BYTES || !ngp_usable(dst,device) ||
        dst->width!=OF43_WIDTH || dst->height!=OF43_HEIGHT ||
        s->session!=dst->session || s->sequence!=dst->sequence) return OF43_INVALID;
    const uint32_t *pixels;
    int rc=of43_take(s,&pixels);
    if (rc!=OF43_OK) return rc;
    memcpy(mapped,pixels,OF43_BYTES);
    return of43_retire(s);
}
#endif
