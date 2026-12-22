/* SPDX-License-Identifier: GPL-3.0-or-later
 * Hangar owns process graphics initialization. The presenter uses only
 * completed shared CPU/GPU addresses and waits before handing off output. */
#include "../gpu.h"
#include "../bridge.h"
#include "recorder.h"
#include "timing.h"
#include "convert_record55.h"
#include "convert55.h"
#include "fixture55.h"
#include "agc_private.h"
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <ps5platform/klog.h>
#include <stdio.h>

extern int sceKernelUsleep(unsigned);
struct agc_sample agc_time;
enum { ALIGN=2097152, CMD_WORDS=65536, MARKER=0x7151, CODE_SLOT=65536 };
#if defined(LAB_OVERLAP58) && !defined(LAB_BATCH57)
#error Lab 58 requires Lab 57 batching
#endif
#include "device.inc"

static struct ng_image inputs[2],outputs[3],images[3];
#ifndef LAB_HDR64
static unsigned height;
#endif
static uint32_t summary[4];
static unsigned char *programs;
struct program { const void *data; unsigned bytes; };
#define SHADER(name) {convert55_##name,sizeof convert55_##name}
#ifdef LAB_HDR64
#include "hdr64.inc"
#else
static const struct program shaders[]={
    SHADER(in1080),SHADER(in1440),SHADER(in2160),
    SHADER(out1080),SHADER(out1440),SHADER(out2160),SHADER(real)
};

static int close_graph(void)
{
    if (unsafe_gpu) return 0;
    height=0;
    return release(&video) && release(&work) && release(&fixed);
}

int ngp_flow(unsigned h)
{
    if (unsafe_gpu || recorder.pending || (h!=1080 && h!=1440 && h!=2160)) return 0;
    if (height==h) return 1;
    const void *pack=h==1080?pack1080:h==1440?pack1440:pack33;
    size_t size=h==1080?sizeof pack1080:h==1440?sizeof pack1440:sizeof pack33;
    unsigned w=h*16/9;
    if (!close_graph() || !native_open(&recorder,pack,size,w,h,65536)) return 0;
    struct ng_graph *g=&recorder.graph;
    if (g->fixed_bytes>16*1024*1024 || g->images_bytes>256*1024*1024) return 0;
    size_t code_at=(g->fixed_bytes+255u)&~(size_t)255u;
    void *hint=(void *)(uintptr_t)(((uint64_t)g->address32_hi<<32)+0x10000000u);
    if (!alloc(&fixed,code_at+8*CODE_SLOT,12,hint) ||
        !ng_graph_reach(g,(uintptr_t)fixed.ptr) || !alloc(&work,g->images_bytes,12,NULL)) return 0;
    programs=(unsigned char *)fixed.ptr+code_at;
    for (unsigned i=0;i<7;i++) {
        void *code=programs+i*CODE_SLOT;
        if (!native_convert55_place(shaders[i].data,shaders[i].bytes,code,(uintptr_t)code,CODE_SLOT))
            return 0;
    }
    flush(programs,7*CODE_SLOT);
    struct ng_image frame;
    if (ng_image_linear(&frame,NG_FMT_RGBA8,w,h) || frame.pitch!=w) return 0;
    size_t stride=round_up(frame.bytes);
    if (!alloc(&video,3*stride,3,NULL)) return 0;
    for (unsigned i=0;i<3;i++) {
        images[i]=frame;
        images[i].address=(uintptr_t)video.ptr+i*stride;
    }
    height=h;
    return 1;
}

/* Each dispatch in a live batch needs its own descriptor table. */
static int record_conversion(enum native_convert55_kind kind,const struct ng_image *src,
                             const struct ng_image *dst,unsigned slot,struct ng_words *out)
{
    unsigned index=kind==NATIVE_CONVERT55_REAL?6:
        (kind==NATIVE_CONVERT55_IN?0:3)+(height==1080?0:height==1440?1:2);
    const struct program *prog=&shaders[index];
    void *table=programs+7*CODE_SLOT+slot*64;
    if (!native_convert55_record(kind,prog->data,prog->bytes,
            (uintptr_t)(programs+index*CODE_SLOT),table,(uintptr_t)table,64,src,dst,out))
        return 0;
    flush(table,64);
    return 1;
}

#endif

#include "batch.inc"

#ifndef LAB_HDR64
static int convert(enum native_convert55_kind kind,const struct ng_image *src,
                   const struct ng_image *dst)
{
    if (unsafe_gpu || !height) return 0;
    struct batch batch=begin_batch(0);
    return record_conversion(kind,src,dst,0,&batch.out) &&
           send_batch(&batch) && wait_batch(&batch);
}

#endif
#ifdef LAB_BATCH57
static int record_graph(struct batch *batch,unsigned seq,const struct ng_image *x,
                        const struct ng_image *y,int seed,const struct ng_image *out)
{
    volatile uint64_t *stamps=(volatile uint64_t *)(batch->done+2);
    size_t count;
    int generated;
    agc_emit_timestamp(&batch->out,(uintptr_t)stamps);
    size_t capacity=(size_t)(batch->out.end-batch->out.at)-AGC_STAMP_WORDS-NG_DONE_WORDS;
    if (!native_record(&recorder,1,seq,x,y,images+2,images+2,batch->out.at,
                       capacity,&count,&generated) || generated!=!seed) return 0;
    batch->out.at+=count;
    agc_emit_timestamp(&batch->out,(uintptr_t)(stamps+1));
    if (out) {
        /* Keep the conversion dependency fence separate from the graph fence. */
        ng_emit_barrier(&batch->out,(uintptr_t)(batch->done+6),1);
#ifndef LAB_COMPACT65
        if (!record_conversion(NATIVE_CONVERT55_OUT,images+2,out,2,&batch->out)) return 0;
#endif
#ifdef LAB_HDR64
        if (!summary64(&batch->out,batch->done,inputs+(seq-1)%2,inputs+seq%2,out)) return 0;
#endif
    }
    return !batch->out.overflow;
}

static int flush_graph(int seed)
{
    const struct ng_graph *g=&recorder.graph;
    size_t offset=(size_t)g->ring_at+(size_t)g->place*g->ring_step;
    if (g->fixed_bytes>fixed.bytes || offset>g->fixed_bytes ||
        g->ring_step>g->fixed_bytes-offset) return 0;
    if (seed) flush(fixed.ptr,g->fixed_bytes);
    else flush((char *)fixed.ptr+offset,g->ring_step);
    return 1;
}

static int finish_graph(struct batch *batch,int seed)
{
    if (!send_batch(batch)) return 0;
    agc_mark(AGC_SEND);
    if (!wait_batch(batch) || !native_complete(&recorder)) return 0;
    agc_mark(AGC_WAIT);
    volatile uint64_t *stamps=(volatile uint64_t *)(batch->done+2);
    uint64_t span=agc_timestamp_delta(stamps[0],stamps[1]);
    if (seed) seed_gpu_ticks=span;
    else agc_time.gpu_ticks=seeded_timestamp ?
        (seed_gpu_ticks && span ? seed_gpu_ticks+span : 0) : span;
    seeded_timestamp=seed;
    return 1;
}
#endif

#ifdef LAB_HDR64
int gpu_source(unsigned scene,unsigned id)
{
    if (scene!=ORBIT || id>LAB_PAIRS || unsafe_gpu) return __LINE__;
    uint32_t *clock=(uint32_t *)(programs+7*CODE_SLOT+512);
    *clock=id;
    flush(clock,64);
    struct batch batch=begin_batch(0);
    const struct ng_image tick={.address=(uintptr_t)clock,.bytes=4};
    const struct ng_image *views[]={inputs+id%2,&tick};
    if (!dispatch64(&batch.out,SCENE64,0,views,2) || !send_batch(&batch) || !wait_batch(&batch))
        return unsafe_gpu?-__LINE__:__LINE__;
    return 0;
}

static int convert(enum native_convert55_kind kind,const struct ng_image *src,
                   const struct ng_image *dst)
{
    struct batch batch=begin_batch(0);
#ifdef LAB_COMPACT65
    if (kind!=NATIVE_CONVERT55_REAL) return 0;
    kind=NATIVE_CONVERT55_OUT;
#endif
    return record_conversion(kind,src,dst,0,&batch.out) &&
           summary64(&batch.out,batch.done,src,src,dst) && send_batch(&batch) && wait_batch(&batch);
}
#else
int gpu_open(void) { return 0; }
uint64_t graph_bytes(void) { return fixed.bytes+work.bytes+video.bytes+command.bytes; }
uint64_t probe_bytes(void) { return sizeof summary; }
const uint32_t *gpu_summary(void) { return summary; }

int gpu_import_history(void *pages,unsigned stride)
{
    if (!pages || stride!=BR_STRIDE) return __LINE__;
    for (unsigned i=0;i<2;i++) {
        if (ng_image_linear(inputs+i,NG_FMT_RGBA8,LAB_W,LAB_H) || inputs[i].bytes>stride)
            return __LINE__;
        inputs[i].address=(uintptr_t)pages+i*stride;
    }
    return 0;
}

int gpu_attach(void *base,unsigned stride,unsigned count)
{
    size_t command_bytes=COMMAND_STRIDE*sizeof(uint32_t);
#ifdef LAB_OVERLAP58
    command_bytes*=2;
#endif
    if (!base || count!=3 || !alloc(&command,command_bytes,12,NULL)) return __LINE__;
    for (unsigned i=0;i<count;i++) {
        if (ng_image_tiled(outputs+i,NG_FMT_RGBA8,LAB_W,LAB_H) || outputs[i].bytes>stride)
            return __LINE__;
        outputs[i].address=(uintptr_t)base+i*stride;
    }
    /* The producer is stopped and no scanout has been queued. */
    uint32_t *source=(uint32_t *)(uintptr_t)inputs[0].address;
    fixture55_fill(source);
    flush(source,BR_BYTES);
    const unsigned sizes[]={1080,1440,2160};
    for (unsigned i=0;i<3;i++) {
        unsigned h=sizes[i];
        if (!ngp_flow(h) || !convert(NATIVE_CONVERT55_IN,inputs,images) ||
            !convert(NATIVE_CONVERT55_OUT,images,outputs) ||
            !convert(NATIVE_CONVERT55_REAL,inputs,outputs+1)) return unsafe_gpu?-__LINE__:__LINE__;
        flush(video.ptr,images[0].bytes);
        flush(base,2*stride);
        int ok=fixture55_check(h,video.ptr,base,(uint32_t *)((char *)base+stride));
        char line[100];
        snprintf(line,sizeof line,"[PresentLab] conversion lab=55 height=%u pass=%u\n",h,(unsigned)ok);
        sceKernelDebugOutText(0,line);
        if (!ok) return __LINE__;
    }
    return 0;
}

int gpu_source(unsigned scene,unsigned id)
{
    if (scene!=ORBIT || id>LAB_PAIRS) return __LINE__;
    int rc=bridge_receive(id,(void *)(uintptr_t)inputs[id%2].address);
    return rc==1?0:rc<0?rc:__LINE__;
}

static void probe(const struct ng_image *a,const struct ng_image *b,const struct ng_image *out)
{
    uint32_t sig=2166136261u,flags=0,alpha=0;
    const uint32_t *pa=(const uint32_t *)(uintptr_t)a->address;
    const uint32_t *pb=(const uint32_t *)(uintptr_t)b->address;
    const uint32_t *po=(const uint32_t *)(uintptr_t)out->address;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240) {
        unsigned i=y*LAB_W+x;
        uint32_t u=pa[i],v=pb[i],pixel=po[display_tile(x,y,15)];
        uint32_t avg=(u&v)+(((u^v)&0xfefefefeu)>>1);
        sig=(sig^pixel)*16777619u;
        if ((pixel^avg)&0xffffffu) flags|=1;
        if ((pixel^u)&0xffffffu) flags|=2;
        if ((pixel^v)&0xffffffu) flags|=4;
        alpha|=pixel^0xff000000u;
    }
    summary[0]=sig; summary[1]=flags; summary[2]=alpha>>24;
}
#endif

int gpu_render(const lab_frame *f)
{
#ifdef LAB_HDR64
    if (f->slot>=2) return __LINE__;
#ifdef LAB_COMPACT65
    if (f->slot!=(unsigned)(f->kind==MID)) return __LINE__;
#endif
#endif
    if (unsafe_gpu || f->slot>=3 || f->b>LAB_PAIRS ||
        (f->kind==MID?f->a+1!=f->b:f->kind!=REAL || f->a!=f->b)) return __LINE__;
#ifndef LAB_COMPACT65
    const struct ng_image *a=inputs+f->a%2;
#endif
    const struct ng_image *b=inputs+f->b%2,*out=outputs+f->slot;
    if (f->kind==REAL) {
        if (!f->b && !native_reset(&recorder)) return __LINE__;
        if (!convert(NATIVE_CONVERT55_REAL,b,out)) return unsafe_gpu?-__LINE__:__LINE__;
    } else {
        agc_time=(struct agc_sample){.start=sceKernelGetProcessTime()};
        const struct ng_image *x=images+f->a%2,*y=images+f->b%2;
        int seed=!recorder.valid || recorder.sequence!=f->a;
        if (seed) {
            if (!native_reset(&recorder)) return __LINE__;
            memset(work.ptr,0,work.bytes);
            flush(work.ptr,work.bytes);
            if (!native_place(&recorder,fixed.ptr,(uintptr_t)fixed.ptr,(uintptr_t)work.ptr)) return __LINE__;
        }
        agc_mark(VK_PREP);
#ifdef LAB_BATCH57
#ifdef LAB_COMPACT65
        const unsigned graph_span=0;
#else
        struct batch inbound=begin_batch(0);
        if ((seed && !record_conversion(NATIVE_CONVERT55_IN,a,x,0,&inbound.out)) ||
            !record_conversion(NATIVE_CONVERT55_IN,b,y,1,&inbound.out) ||
            !send_batch(&inbound)) return unsafe_gpu?-__LINE__:__LINE__;
#ifdef LAB_OVERLAP58
        const unsigned graph_span=1;
#else
        const unsigned graph_span=0;
        if (!wait_batch(&inbound)) return -__LINE__;
        agc_mark(VK_IN);
#endif
#endif
        struct batch graph=begin_batch(graph_span);
        int recorded=record_graph(&graph,seed?f->a:f->b,x,seed?x:y,seed,seed?NULL:out);
        agc_mark(AGC_RECORD);
        if (recorded) recorded=flush_graph(seed);
        agc_mark(AGC_CACHE);
#if defined(LAB_OVERLAP58) && !defined(LAB_COMPACT65)
        /* The graph's CPU recording and cache flush use separate command and
         * descriptor storage while the inbound GPU conversion is in flight. */
        if (!wait_batch(&inbound)) return -__LINE__;
        agc_mark(VK_IN);
#endif
        if (!recorded || !finish_graph(&graph,seed)) return unsafe_gpu?-__LINE__:__LINE__;
        if (seed) {
            graph=begin_batch(graph_span);
            if (!record_graph(&graph,f->b,x,y,0,out)) return __LINE__;
            agc_mark(AGC_RECORD);
            if (!flush_graph(0)) return __LINE__;
            agc_mark(AGC_CACHE);
            if (!finish_graph(&graph,0)) return unsafe_gpu?-__LINE__:__LINE__;
        }
#else
        if ((seed && !convert(NATIVE_CONVERT55_IN,a,x)) ||
            !convert(NATIVE_CONVERT55_IN,b,y)) return unsafe_gpu?-__LINE__:__LINE__;
        agc_mark(VK_IN);
        if ((seed && !submit(1,f->a,x,x,images+2,0)) ||
            !submit(1,f->b,x,y,images+2,1)) return unsafe_gpu?-__LINE__:__LINE__;
#endif
        agc_time.dispatches=recorder.stats.dispatches;
        agc_time.barriers=recorder.stats.barriers;
        agc_time.flushes=recorder.stats.flushes;
        agc_time.words=recorder.stats.words;
#ifndef LAB_BATCH57
        agc_mark(VK_FINISH);
        if (!convert(NATIVE_CONVERT55_OUT,images+2,out)) return unsafe_gpu?-__LINE__:__LINE__;
        agc_mark(VK_OUT);
#endif
    }
#ifdef LAB_HDR64
    flush(report64,64);
    memcpy(summary,report64,3*sizeof(uint32_t));
#else
    probe(a,b,out);
#endif
    return 0;
}

void gpu_detach(void) { }
void gpu_close(void)
{
    if (close_graph()) release(&command);
}
