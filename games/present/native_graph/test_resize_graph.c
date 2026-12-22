/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Structural check only. No GPU submission and no quality claims. */
#include "recorder.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv)
{
    if (argc!=4) return 2;
    unsigned width=(unsigned)strtoul(argv[2],NULL,10);
    unsigned height=(unsigned)strtoul(argv[3],NULL,10);
    FILE *f=fopen(argv[1],"rb");
    if (!f || fseek(f,0,SEEK_END)) return 1;
    long size=ftell(f);
    if (size<=0 || fseek(f,0,SEEK_SET)) return 1;
    void *pack=malloc((size_t)size);
    if (!pack || fread(pack,1,(size_t)size,f)!=(size_t)size || fclose(f)) return 1;
    struct native_recorder r;
    if (!native_open(&r,pack,(size_t)size,width,height,65536)) return 1;
    uint8_t *fixed=calloc(1,(size_t)r.graph.fixed_bytes);
    uint32_t *words=calloc(65536,sizeof *words);
    uint64_t gpu=((uint64_t)r.graph.address32_hi<<32)+0x10000000;
    struct ng_image a,b,out;
    if (!fixed || !words || !native_place(&r,fixed,gpu,UINT64_C(0x1000000000)) ||
        ng_image_linear(&a,NG_FMT_RGBA8,width,height)) return 1;
    b=out=a;
    a.address=UINT64_C(0x2000000000);
    b.address=UINT64_C(0x2100000000);
    out.address=UINT64_C(0x2200000000);
    for (unsigned i=0;i<2;i++) {
        size_t n=0;
        int generated=-1;
        if (!native_record(&r,1,i,&a,&b,&out,&out,words,65536,&n,&generated) ||
            !n || generated!=(int)i || !native_complete(&r)) return 1;
    }
    printf("PASS structural recording %ux%u; no GPU submission\n",width,height);
    free(words);
    free(fixed);
    free(pack);
    return 0;
}
