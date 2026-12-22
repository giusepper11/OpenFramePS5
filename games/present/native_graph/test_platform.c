/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host-only fake platform. It does not execute GPU commands. */
#define _GNU_SOURCE
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <ps5platform/videoout.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

static size_t lengths[8];
static void *maps[8];
static unsigned allocated, mapped, submissions, flips, freed;
static uint64_t tag,clock_us;
static int registered;
static int failure(const char *name) { const char *s=getenv("NATIVE_MOCK_FAIL"); return s && !strcmp(s,name); }

int32_t sceAgcInit(uint32_t version) { return version==PS5_AGC_INIT_VERSION?0:-1; }
int32_t sceAgcSuspendPoint(void) { return 0; }
int32_t sceAgcDriverSubmitDcb(struct ps5_agc_submit_description *d)
{
    if (!d || !d->words || d->word_count<8 || !maps[2]) return -1;
    uint32_t *end=(uint32_t *)d->words+d->word_count;
    uint64_t address=(uint64_t)end[-5] | (uint64_t)end[-4]<<32;
    if (++submissions==2 && failure("submit")) return -1;
    if (submissions==1 && failure("gpu-timeout")) return 0;
    if (submissions>=2) memset((char *)maps[2]+lengths[2]*2/3,0x80,lengths[2]/3);
    *(uint32_t *)(uintptr_t)address=end[-3];
    return 0;
}
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(1)<<34; }
int32_t sceKernelAllocateDirectMemory(int64_t a,int64_t b,size_t n,size_t align,int type,int64_t *phys)
{
    (void)a; (void)b; (void)align; (void)type;
    if (allocated>=8) return -1;
    lengths[allocated]=n; *phys=allocated++; return 0;
}
int32_t sceKernelMapDirectMemory(void **ptr,size_t n,int prot,int flags,int64_t phys,size_t align)
{
    (void)prot; (void)flags; (void)align;
    int mode=MAP_PRIVATE|MAP_ANONYMOUS;
    if (*ptr) mode|=MAP_FIXED_NOREPLACE;
    void *p=mmap(*ptr,n,PROT_READ|PROT_WRITE,mode,-1,0);
    if (p==MAP_FAILED || phys<0 || phys>=8) return -1;
    maps[phys]=p; *ptr=p; mapped++; return 0;
}
int32_t sceKernelMunmap(void *p,size_t n) { if (munmap(p,n)) return -1; freed++; return 0; }
int32_t sceKernelReleaseDirectMemory(int64_t p,size_t n) { (void)p; (void)n; return 0; }
int sceKernelUsleep(unsigned n) { (void)n; return 0; }
uint64_t sceKernelGetProcessTime(void) { return clock_us; }
int sceKernelDebugOutText(int channel,const char *s) { (void)channel; fputs(s,stdout); return 0; }
int sceVideoOutOpen(int32_t user,int32_t bus,int32_t index,const void *p)
{ (void)user; (void)bus; (void)index; (void)p; return 1; }
int sceVideoOutClose(int32_t h) { (void)h; return 0; }
int sceVideoOutSetFlipRate(int32_t h,int32_t rate) { (void)h; (void)rate; return 0; }
void sceVideoOutSetBufferAttribute2(void *a,uint64_t f,uint32_t t,uint32_t w,uint32_t h,uint64_t x,uint32_t y,uint64_t z)
{ (void)a; (void)f; (void)t; (void)w; (void)h; (void)x; (void)y; (void)z; }
int sceVideoOutRegisterBuffers2(int32_t h,int32_t set,int32_t start,struct ps5_video_out_buffer *b,int32_t n,void *a,int32_t r,void *o)
{ (void)h; (void)set; (void)start; (void)b; (void)a; (void)r; (void)o; registered=n==3; return registered?0:-1; }
int sceVideoOutSubmitFlip(int32_t h,int32_t slot,uint32_t mode,int64_t value)
{
    (void)h;
    if (!registered || mode!=PS5_VIDEO_OUT_FLIP_VSYNC ||
        (flips<181 && (slot!=(flips==0?0:(flips&1u)?2:((flips/2)&1u)?1:0) ||
                       value!=(int64_t)flips+1)) ||
        (flips==181 && (slot!=-1 || value!=0x7fffffff)) || flips>181) return -1;
    if (slot>=0) clock_us+=16683+(failure("late") && flips==3?20000:0);
    tag=(uint64_t)value; flips++; return 0;
}
int sceVideoOutGetFlipStatus(int32_t h,uint64_t status[PS5_VIDEO_OUT_FLIP_STATUS_WORDS])
{ (void)h; status[3]=failure("flip")?0:tag; return 0; }
int sceVideoOutUnregisterBuffers(int32_t h,int32_t set)
{ (void)h; (void)set; registered=0; return 0; }
__attribute__((destructor)) static void verify(void)
{
    if (failure("format") && !allocated && !mapped && !submissions && !flips && !registered) return;
    int expected=failure("late") ? submissions==91 && flips==182 && freed==4 && !registered :
                 failure("gpu-timeout") ? submissions==1 && flips==0 && freed==0 && !registered :
                 failure("submit") ? submissions==2 && flips==0 && freed==0 && !registered :
                 failure("flip") ? submissions==2 && flips==1 && freed==0 && registered :
                 submissions==93 && flips==182 && freed==4 && !registered;
    if (!expected || allocated!=4 || mapped!=4) {
        fprintf(stderr,"fake platform lifecycle mismatch: submissions=%u flips=%u allocations=%u maps=%u freed=%u\n",
                submissions,flips,allocated,mapped,freed);
        _Exit(99);
    }
}
