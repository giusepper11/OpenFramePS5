/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "contract66.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define REJECT(field,value) do { of66_pair bad=pair; bad.field=value; CHECK(!pair66(&bad)); } while (0)

int main(void)
{
    const of66_pair pair={
        {0x10000000,3840*2160*8,3840,2160,30720,OF66_LINEAR_RGBA16F},
        {0x14000000,3840*2160*8,3840,2160,30720,OF66_LINEAR_RGBA16F},
        {0x18000000,30*17*65536,3840,2160,0,OF66_TILED_64KB_RX_PQ10},
        1,0,1,1,1
    };
    CHECK(pair66(&pair) && !pair66(NULL));
    REJECT(older_ready,0);
    REJECT(newer_ready,0);
    REJECT(output_retired,0);
    REJECT(session,0);
    REJECT(sequence,UINT64_MAX);
    REJECT(older.address,0);
    REJECT(newer.address,pair.older.address+65536);
    REJECT(newer.address,pair.newer.address+4);
    REJECT(newer.bytes,UINT64_MAX);
    REJECT(older.width,1920);
    REJECT(newer.height,1080);
    REJECT(newer.pitch_bytes,15360);
    REJECT(output.layout,OF66_LINEAR_RGBA16F);
    REJECT(output.pitch_bytes,15360);
    REJECT(output.address,pair.newer.address);
    REJECT(output.address,(UINT64_C(1)<<48)-65536);
    REJECT(output.bytes,3840*2160*4);
    REJECT(older.bytes,pair.older.bytes-1);
    puts("PASS synthetic AGC borrowed surface contract");
    return 0;
}
