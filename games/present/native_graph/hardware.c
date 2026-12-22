/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Standalone, experimental PS5 AGC and VideoOut test; no game injection. */
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <ps5platform/videoout.h>
#include <ps5platform/klog.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "recorder.h"

extern int sceKernelUsleep(unsigned);
extern uint64_t sceKernelGetProcessTime(void);
#ifndef NATIVE_GRAPH_HOST_TEST
extern int sceSystemServiceLoadExec(const char *,const char *const []);
#endif
enum { W=3840, H=2160, ALIGN=2097152, CMD_WORDS=65536, MARKER=0x7151,
       PAIRS=90, FLIPS=2*PAIRS, BLANK=0x7fffffff };
static struct native_recorder recorder;
struct memory { void *ptr; int64_t phys; size_t bytes; };
static struct memory fixed, work, video, command;
static int video_handle=-1, registered, unsafe_gpu, unsafe_display;
static void log_line(const char *s) { sceKernelDebugOutText(0,s); }
static size_t round_up(size_t n) { return (n+ALIGN-1u)&~(size_t)(ALIGN-1u); }

/* CPU cache writeback plus invalidation, before GPU use and after GPU writes. */
static void flush(const void *p, size_t n)
{
    uintptr_t first=(uintptr_t)p&~(uintptr_t)63, end=(uintptr_t)p+n;
    __asm__ volatile("mfence" ::: "memory");
    for (uintptr_t a=first;a<end;a+=64) __asm__ volatile("clflushopt %0" : "+m"(*(volatile char *)a));
    __asm__ volatile("mfence" ::: "memory");
}
static int alloc(struct memory *m,size_t bytes,int type,void *hint)
{
    m->bytes=round_up(bytes); m->phys=-1; m->ptr=hint;
    if (sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),m->bytes,ALIGN,type,&m->phys)) {
        m->ptr=NULL; return 0;
    }
    if (sceKernelMapDirectMemory(&m->ptr,m->bytes,0x33,0,m->phys,ALIGN)) {
        sceKernelReleaseDirectMemory(m->phys,m->bytes); m->phys=-1; m->ptr=NULL; return 0;
    }
    return 1;
}
static int release(struct memory *m)
{
    if (!m->ptr) return 1;
    if (sceKernelMunmap(m->ptr,m->bytes)) return 0;
    m->ptr=NULL;
    return m->phys<0 || !sceKernelReleaseDirectMemory(m->phys,m->bytes);
}
static int flip(int slot,unsigned tag)
{
    if (sceVideoOutSubmitFlip(video_handle,slot,PS5_VIDEO_OUT_FLIP_VSYNC,tag)) return 0;
    unsafe_display=1;
    for (unsigned n=0;n<4000;n++) {
        uint64_t status[PS5_VIDEO_OUT_FLIP_STATUS_WORDS]={0};
        if (!sceVideoOutGetFlipStatus(video_handle,status) && status[3]==tag) {
            unsafe_display=0; return 1;
        }
        sceKernelUsleep(500);
    }
    return 0;
}
static int cleanup(void)
{
    if (unsafe_gpu || unsafe_display) { log_line("[native-fg] outstanding work, not releasing mappings\n"); return 0; }
    if (registered) {
        if (!flip(-1,BLANK) || sceVideoOutUnregisterBuffers(video_handle,0)) return 0;
        registered=0;
    }
    if (video_handle>=0 && sceVideoOutClose(video_handle)) return 0;
    int ok=release(&command);
    ok=release(&video) && ok;
    ok=release(&work) && ok;
    ok=release(&fixed) && ok;
    return ok;
}
static void picture(uint8_t *p,unsigned shift)
{
    for (unsigned y=0;y<H;y++) for (unsigned x=0;x<W;x++) {
        unsigned checker=((x/128)^(y/128))&1u;
        unsigned square=x>=500+shift && x<1400+shift && y>=600 && y<1500;
        uint32_t c=square ? 0xffffb020u : checker ? 0xff353535u : 0xff171717u;
        *(uint32_t *)(void *)(p+ng_tiled_offset(W,x,y))=c;
    }
}
/* Persist a downsampled A / midpoint / B contact sheet for visual review. */
static int save_evidence(const uint8_t *a,const uint8_t *mid,const uint8_t *b)
{
#ifdef NATIVE_GRAPH_HOST_TEST
    const char *path=getenv("NATIVE_FG_EVIDENCE");
    if (!path) return 0;
#else
    const char *path="/data/openframe/native-fg-capture-v5.ppm";
#endif
    FILE *f=fopen(path,"wb");
    if (!f) return 0;
    char header[64];
    int n=snprintf(header,sizeof header,"P6\n%d %d\n255\n",3*W/4,H/4);
    int ok=n>0 && (size_t)n<sizeof header && fwrite(header,1,(size_t)n,f)==(size_t)n;
    unsigned char row[3*W/4*3];
    const uint8_t *image[3]={a,mid,b};
    for (unsigned y=0;ok && y<H;y+=4) {
        size_t pos=0;
        for (unsigned i=0;i<3;i++) for (unsigned x=0;x<W;x+=4) {
            size_t off=(size_t)ng_tiled_offset(W,x,y);
            row[pos++]=image[i][off+2]; row[pos++]=image[i][off+1]; row[pos++]=image[i][off];
        }
        ok=fwrite(row,1,pos,f)==pos;
    }
    if (fclose(f)) ok=0;
    return ok;
}
static uint64_t fingerprint(const uint8_t *image)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for (unsigned y=0;y<H;y+=8) for (unsigned x=0;x<W;x+=8) {
        size_t off=(size_t)ng_tiled_offset(W,x,y);
        for (unsigned c=0;c<4;c++) { h^=image[off+c]; h*=UINT64_C(1099511628211); }
    }
    return h;
}
static int submit(uint64_t session,uint64_t seq,const struct ng_image *a,
                  const struct ng_image *b,const struct ng_image *out,int expected)
{
    uint32_t *words=(uint32_t *)command.ptr;
    volatile uint32_t *marker=(volatile uint32_t *)((uint8_t *)command.ptr+CMD_WORDS*4);
    size_t count=0; int generated=0;
    if (!native_record(&recorder,session,seq,a,b,out,out,words,CMD_WORDS-NG_DONE_WORDS,&count,&generated) ||
        generated!=expected) return 0;
    *marker=0;
    struct ng_words ending={words+count,words+CMD_WORDS,0};
    ng_emit_done(&ending,(uint64_t)(uintptr_t)marker,MARKER);
    if (ending.overflow) return 0;
    flush(fixed.ptr,fixed.bytes); flush(command.ptr,command.bytes);
    struct ps5_agc_submit_description d={.words=words,.word_count=(uint32_t)(ending.at-words)};
    unsafe_gpu=1;
    if (sceAgcDriverSubmitDcb(&d) || sceAgcSuspendPoint()) return 0;
    for (unsigned n=0;n<10000;n++) {
        flush((const void *)marker,sizeof *marker);
        if (*marker==MARKER) {
            unsafe_gpu=0;
            return native_complete(&recorder);
        }
        sceKernelUsleep(500);
    }
    return 0;
}
int main(void)
{
    int ok=0; void *pack=NULL; uint64_t elapsed=0,max_interval=0,max_gpu=0;
    unsigned late=0,generated_pairs=0;
    const char *stage="open pack";
    log_line("[native-fg] continuous generation test start\n");
#ifdef NATIVE_GRAPH_HOST_TEST
    const char *pack_path=getenv("NGP_PACK");
    if (!pack_path) goto done;
#else
    const char *pack_path="/data/openframe/lsfg4.ngp";
#endif
    FILE *f=fopen(pack_path,"rb");
    if (!f) { log_line("[native-fg] missing external pack\n"); goto done; }
    if (fseek(f,0,SEEK_END)) { fclose(f); goto done; }
    long size=ftell(f);
    if (size<=0 || size>16*1024*1024 || fseek(f,0,SEEK_SET)) { fclose(f); goto done; }
    pack=malloc((size_t)size);
    if (!pack || fread(pack,1,(size_t)size,f)!=(size_t)size) { fclose(f); goto done; }
    fclose(f);
    stage="validate graph";
    if (!native_open(&recorder,pack,(uint64_t)size,W,H,65536) ||
        recorder.graph.fixed_bytes>16*1024*1024 || recorder.graph.images_bytes>256*1024*1024) goto done;
    struct ng_image a,b,out;
    if (ng_image_tiled(&a,NG_FMT_RGBA8,W,H)) goto done;
    size_t stride=round_up((size_t)a.bytes);
    stage="initialize AGC and allocate";
    if (sceAgcInit(PS5_AGC_INIT_VERSION) ||
        !alloc(&fixed,(size_t)recorder.graph.fixed_bytes,12,
               (void *)(uintptr_t)(((uint64_t)recorder.graph.address32_hi<<32)+0x10000000u)) ||
        !ng_graph_reach(&recorder.graph,(uint64_t)(uintptr_t)fixed.ptr) ||
        !alloc(&work,(size_t)recorder.graph.images_bytes,12,NULL) ||
        !alloc(&video,stride*3,3,NULL) || !alloc(&command,CMD_WORDS*4+64,12,NULL)) goto done;
    memset(work.ptr,0,work.bytes); memset(video.ptr,0,video.bytes);
    flush(work.ptr,work.bytes);
    stage="place graph";
    if (!native_place(&recorder,fixed.ptr,(uint64_t)(uintptr_t)fixed.ptr,(uint64_t)(uintptr_t)work.ptr)) goto done;
    uint8_t *pa=video.ptr,*pb=pa+stride,*pm=pb+stride;
    picture(pa,0); picture(pb,64); flush(video.ptr,video.bytes);
    b=out=a; a.address=(uint64_t)(uintptr_t)pa; b.address=(uint64_t)(uintptr_t)pb;
    out.address=(uint64_t)(uintptr_t)pm;
    stage="submit graph";
    if (!submit(1,0,&a,&a,&out,0) || !submit(1,1,&a,&b,&out,1)) {
        log_line("[native-fg] GPU submit or completion failed\n"); goto done;
    }
    generated_pairs=1;
    flush(pm,stride);
    unsigned distinct_a=0,distinct_b=0,distinct_average=0;
    for (unsigned y=0;y<H;y+=16) for (unsigned x=0;x<W;x+=16) {
        size_t offset=(size_t)ng_tiled_offset(W,x,y);
        for (unsigned c=0;c<3;c++) {
            unsigned av=pa[offset+c], bv=pb[offset+c], mv=pm[offset+c];
            distinct_a+=mv!=av; distinct_b+=mv!=bv; distinct_average+=mv!=(av+bv)/2;
        }
    }
    char line[256];
    snprintf(line,sizeof line,"[native-fg] GPU completed grid-differences A=%u B=%u mean=%u\n",
             distinct_a,distinct_b,distinct_average); log_line(line);
    if (!distinct_a || !distinct_b || !distinct_average) goto done;
    uint64_t reference=fingerprint(pm);
    stage="save evidence";
    if (!save_evidence(pa,pm,pb)) goto done;
    stage="open display";
    video_handle=sceVideoOutOpen(PS5_VIDEO_OUT_USER_SYSTEM,0,0,NULL);
    if (video_handle<0 || sceVideoOutSetFlipRate(video_handle,0)) goto done;
    struct ps5_video_out_buffer buffers[3]={0};
    buffers[0].data=pa; buffers[1].data=pb; buffers[2].data=pm;
    uint64_t attr[10]={0};
    sceVideoOutSetBufferAttribute2(attr,PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,
                                   PS5_VIDEO_OUT_TILING_64KB_R_X,W,H,0,0,0);
    if (sceVideoOutRegisterBuffers2(video_handle,0,0,buffers,3,attr,0,NULL)) goto done;
    registered=1;
    stage="present frames";
    if (!flip(0,1)) goto done;
    uint64_t start=sceKernelGetProcessTime(),previous=start;
    unsigned tag=2;
    for (unsigned i=1;i<=PAIRS;i++) {
        if (i>1) {
            const struct ng_image *old=(i&1u)?&a:&b, *current=(i&1u)?&b:&a;
            uint64_t before=sceKernelGetProcessTime();
            if (!submit(1,i,old,current,&out,1)) goto done;
            uint64_t duration=sceKernelGetProcessTime()-before;
            if (duration>max_gpu) max_gpu=duration;
            ++generated_pairs;
        }
        const int sequence[]={2,(i&1u)?1:0};
        for (unsigned j=0;j<2;j++) {
            if (!flip(sequence[j],tag++)) goto done;
            uint64_t now=sceKernelGetProcessTime(),interval=now-previous;
            if (interval>max_interval) max_interval=interval;
            if (interval>25025) ++late;
            previous=now;
        }
    }
    elapsed=sceKernelGetProcessTime()-start;
    if (late) { stage="frame pacing"; goto done; }
    stage="reset replay";
    if (!native_reset(&recorder)) goto done;
    memset(work.ptr,0,work.bytes); memset(pm,0,stride);
    flush(work.ptr,work.bytes); flush(pm,stride);
    if (!native_place(&recorder,fixed.ptr,(uint64_t)(uintptr_t)fixed.ptr,(uint64_t)(uintptr_t)work.ptr) ||
        !submit(2,0,&a,&a,&out,0) || !submit(2,1,&a,&b,&out,1)) goto done;
    flush(pm,stride);
    if (fingerprint(pm)!=reference) goto done;
    log_line("[native-fg] reset replay sampled output matches\n");
    ok=1;
done:
    if (!cleanup()) { ok=0; stage="retire resources"; }
    if (ok) {
        char line[256];
        snprintf(line,sizeof line,"[native-fg] PASS synthetic pairs=%u flips=%u elapsed_us=%llu late=%u max_interval_us=%llu max_gpu_us=%llu\n",
                 generated_pairs,FLIPS,(unsigned long long)elapsed,late,
                 (unsigned long long)max_interval,(unsigned long long)max_gpu); log_line(line);
    } else {
        char line[160];
        snprintf(line,sizeof line,"[native-fg] FAIL stage=%s; generation or presentation not established\n",stage);
        log_line(line);
    }
    free(pack);
#ifndef NATIVE_GRAPH_HOST_TEST
    /* Returning through the CRT raises SIGSYS on the tested Slim. */
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
#else
    return ok?0:1;
#endif
}
