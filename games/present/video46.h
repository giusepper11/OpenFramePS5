#ifndef OPENFRAME_VIDEO46_H
#define OPENFRAME_VIDEO46_H
#include <stdint.h>

#define VIDEO46_PQ UINT64_C(0x8100070422000000)
enum { VIDEO46_WORDS=30*17*16384 };

/* Full 128x128 tiles need no intra-tile swizzle. Five neutral PQ bands
 * at 0, 1, 10, 100 and 203 cd/m2, with opaque two-bit alpha. */
static inline void video46_fill(uint32_t *pixels,unsigned reverse)
{
    static const unsigned codes[]={0,153,307,520,594};
    for (unsigned t=0;t<30*17;t++) {
        unsigned band=t%30/6;
        uint32_t v=codes[reverse?4-band:band];
        uint32_t color=UINT32_C(0xc0000000)|(v<<20)|(v<<10)|v;
        for (unsigned i=0;i<16384;i++) pixels[t*16384+i]=color;
    }
}
#endif
