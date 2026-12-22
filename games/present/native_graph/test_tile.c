/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ng_gpu.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* agc_tile.glsl expresses the offset in 32-bit words. */
static uint32_t shader_offset(uint32_t x,uint32_t y)
{
    uint32_t block=(y/128)*30+x/128;
    return (block<<14) ^ (x&3) ^ ((y&7)<<2) ^ ((x&28)<<3) ^
           ((y&120)<<3) ^ ((x&32)<<4) ^ ((x&64)<<2) ^
           ((y&8)<<7) ^ ((x&80)<<7) ^ ((y&64)<<6);
}
int main(void)
{
    enum { WIDTH=3840, HEIGHT=2160, WORDS=30*17*16384 };
    unsigned char *seen=calloc(WORDS,1);
    if (!seen) return 1;
    for (unsigned y=0;y<HEIGHT;y++) for (unsigned x=0;x<WIDTH;x++) {
        uint32_t word=shader_offset(x,y);
        if (word>=WORDS || seen[word] || (uint64_t)word*4!=ng_tiled_offset(WIDTH,x,y)) {
            fprintf(stderr,"tile mismatch at %u,%u\n",x,y);
            free(seen);
            return 1;
        }
        seen[word]=1;
    }
    free(seen);
    puts("PASS 4K tiled offsets match FGNG for every visible pixel");
    return 0;
}
