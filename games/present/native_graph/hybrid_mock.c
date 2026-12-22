/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LAB_HOST
#error Host simulation only
#endif
#define _GNU_SOURCE
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <assert.h>
#include <stdint.h>
#include <sys/mman.h>
#include <string.h>
#include <time.h>
#ifdef LAB_AGC_TILED
#include "ng_gpu.h"
#endif

uint64_t sceKernelGetProcessTime(void)
{
    struct timespec t;
    assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
}

static unsigned live,submitted;
static void *regions[4];
static size_t lengths[4];
static uint32_t linear[1920*1080];

int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(1)<<34; }
int32_t sceKernelAllocateDirectMemory(int64_t a,int64_t b,size_t n,size_t align,int type,int64_t *phys)
{
    (void)a; (void)b; (void)align; (void)type;
    assert(live<4);
    *phys=live;
    lengths[live++]=n;
    return 0;
}
int32_t sceKernelMapDirectMemory(void **ptr,size_t n,int prot,int flags,int64_t phys,size_t align)
{
    (void)prot; (void)flags; (void)align;
    int mode=MAP_PRIVATE|MAP_ANONYMOUS;
    if (*ptr) mode|=MAP_FIXED_NOREPLACE;
    *ptr=mmap(*ptr,n,PROT_READ|PROT_WRITE,mode,-1,0);
    if (*ptr==MAP_FAILED) return -1;
    regions[phys]=*ptr;
    return 0;
}
int32_t sceKernelMunmap(void *p,size_t n) { return munmap(p,n); }
int32_t sceKernelReleaseDirectMemory(int64_t p,size_t n)
{
    assert(live && lengths[p]==n);
    regions[p]=NULL;
    --live;
    return 0;
}
int sceKernelUsleep(unsigned n) { (void)n; return 0; }
int32_t sceAgcSuspendPoint(void) { return 0; }
const uint32_t *ngp_pixels(void) { return linear; }
int32_t sceAgcDriverSubmitDcb(struct ps5_agc_submit_description *d)
{
    assert(live==4 && d->words==regions[2] && d->word_count>=8);
    uint32_t *end=(uint32_t *)d->words+d->word_count;
    uintptr_t marker=end[-5]|((uint64_t)end[-4]<<32);
    assert(marker==(uintptr_t)regions[2]+65536*4);
#ifdef LAB_AGC_V3
    const uint32_t *begin=d->words;
    const uint32_t *finish=end-16;
    assert(begin[0]==0xc0064900 && begin[1]==0x0030c528 && begin[2]==0x63000000);
    assert(finish[0]==0xc0064900 && finish[1]==0x0030c528 && finish[2]==0x63000000);
    uintptr_t start_address=begin[3]|((uint64_t)begin[4]<<32);
    uintptr_t end_address=finish[3]|((uint64_t)finish[4]<<32);
    assert(start_address==marker+8 && end_address==marker+16);
    *(uint64_t *)start_address=10000;
    *(uint64_t *)end_address=11000;
#endif
    /* Stand in for the graph only. The real Vulkan conversion must write
     * both endpoints and unpack this known RGBA pattern into tiled BGRA. */
    size_t stride=lengths[3]/3;
    unsigned char *base=regions[3];
    assert(base[3] && base[stride+3]);
    unsigned v=lengths[1]>>20;
    uint32_t *mid=(uint32_t *)(base+2*stride);
    for (unsigned y=0;y<2160;y++) for (unsigned x=0;x<3840;x++) {
        unsigned shade=(x/2+y/2)%80;
#ifdef LAB_AGC_TILED
        size_t i=ng_tiled_offset(3840,x,y)/4;
#else
        size_t i=y*3840+x;
#endif
        mid[i]=0xff100000u|(shade<<8)|v;
    }
    for (unsigned y=0;y<1080;y++) for (unsigned x=0;x<1920;x++)
        linear[y*1920+x]=0xff000010u|(((x+y)%80)<<8)|(v<<16);
    *(volatile uint32_t *)marker=end[-3];
    submitted++;
    return 0;
}
__attribute__((destructor)) static void verify(void)
{
    assert(!live && submitted==12);
}
