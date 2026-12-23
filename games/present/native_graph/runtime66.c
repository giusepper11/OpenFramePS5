/* SPDX-License-Identifier: GPL-3.0-or-later
 * Independent AGC runtime. No renderer, VideoOut or Vulkan dependencies. */
#include "contract66.h"
#include "recorder.h"
#include "agc_private.h"
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <string.h>

extern int sceKernelUsleep(unsigned);
extern uint64_t sceKernelGetProcessTime(void);
enum { ALIGN=2097152, CMD_WORDS=65536, MARKER=0x7166 };
#include "memory.inc"
static struct memory fixed, work, command;
static struct native_recorder recorder;
static int active, unsafe_gpu;
static uint64_t pairs, seeds, previous;
#include "batch.inc"

#ifdef LAB_SDK72
#include "gpu_timestamp.h"
static of_agc_config allocator;
static unsigned session_flow;
static of_agc_telemetry telemetry;
static uint64_t seed_ns;
#ifdef LAB_COMPARE74
int lab_reference74;
#endif
of_agc_telemetry of66_telemetry(void) { return telemetry; }

static int load_profile(struct native_recorder *r,unsigned w,unsigned h,int sdr,unsigned flow)
{
    static const struct {
        unsigned height;
        const unsigned char *sdr, *hdr;
        size_t sdr_bytes, hdr_bytes;
    } profiles[]={
        {1080,packsdr1080,packhdr1080,sizeof packsdr1080,sizeof packhdr1080},
        {1440,packsdr1440,packhdr1440,sizeof packsdr1440,sizeof packhdr1440},
        {2160,packsdr2160,pack33,sizeof packsdr2160,sizeof pack33}
    };
    for (unsigned i=0;i<sizeof profiles/sizeof profiles[0];i++) {
        if (profiles[i].height!=h) continue;
        const void *pack=sdr?profiles[i].sdr:profiles[i].hdr;
        size_t bytes=sdr?profiles[i].sdr_bytes:profiles[i].hdr_bytes;
        if (flow==50) {
            if (!sdr || h!=1080) return 0;
            pack=packsdr1080f50;
            bytes=sizeof packsdr1080f50;
        }
#ifdef LAB_COMPARE74
        if (lab_reference74 && pack==packsdr1080) {
            pack=packreference74;
            bytes=sizeof packreference74;
        }
#endif
        /* Only internal linear work images use page alignment. Caller R_X
         * surfaces and graph allocations retain their original alignment. */
        unsigned alignment=4096;
#ifdef LAB_COMPARE74
        if (pack==packreference74) alignment=65536;
#endif
        return (r->ready && r->graph.file==pack) || native_open(r,pack,bytes,w,h,alignment);
    }
    return 0;
}

int of66_requirements(const of_agc_profile *p,of_agc_requirements *out)
{
    /* Separate from the live stream, outside the small platform thread stack. */
    static struct native_recorder probe;
    if (!load_profile(&probe,p->width,p->height,p->input==OF_AGC_SDR8,p->flow))
        return OF66_FAILED;
    out->fixed_bytes=round_up(probe.graph.fixed_bytes);
    out->work_bytes=round_up(probe.graph.images_bytes);
    out->command_bytes=round_up(COMMAND_STRIDE*sizeof(uint32_t));
    return OF66_OK;
}
static int separate(const struct memory *m,const void *ptr,uint64_t bytes)
{
    uintptr_t a=(uintptr_t)m->ptr,b=(uintptr_t)ptr;
    return !a || (a<=b ? b-a>=m->bytes : a-b>=bytes);
}
int of66_external(const of66_surface *s)
{
    void *p=(void *)(uintptr_t)s->address;
    return separate(&fixed,p,s->bytes) && separate(&work,p,s->bytes) && separate(&command,p,s->bytes);
}
static int acquire(struct memory *m,size_t bytes,int type,void *hint)
{
    if (!allocator.allocate) {
        if (!alloc(m,bytes,type,hint)) return 0;
        ++telemetry.allocations;
        return 1;
    }
    bytes=round_up(bytes);
    void *p=allocator.allocate(allocator.user,bytes,type,hint);
    if (!p) return 0;
    uintptr_t a=(uintptr_t)p;
    of66_surface area={.address=a,.bytes=bytes};
    if ((a&(ALIGN-1)) || a>(UINT64_C(1)<<48)-bytes || !of66_external(&area)) {
        allocator.release(allocator.user,p,bytes);
        return 0;
    }
    m->ptr=p;
    m->bytes=bytes;
    ++telemetry.allocations;
    return 1;
}
static int dispose(struct memory *m)
{
    if (!allocator.release) return release(m);
    if (m->ptr) allocator.release(allocator.user,m->ptr,m->bytes);
    m->ptr=NULL;
    return 1;
}
int of66_configure(const of_agc_config *c,const of_agc_profile *p)
{
    if (active || unsafe_gpu) return OF66_INVALID;
    session_flow=p?p->flow:33;
    if (!load_profile(&recorder,p?p->width:3840,p?p->height:2160,
                      p && p->input==OF_AGC_SDR8,session_flow)) return OF66_FAILED;
    allocator=*c;
    return of66_open(c->budget);
}
#else
#define acquire alloc
#define dispose release
#endif

of66_stats of66_memory(void)
{
    return (of66_stats){fixed.bytes,work.bytes,command.bytes,pairs,seeds};
}

int of66_close(void)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    active=0;
    if (!dispose(&command) || !dispose(&work) || !dispose(&fixed)) return OF66_FAILED;
    fixed=work=command=(struct memory){0};
    recorder=(struct native_recorder){0};
    pairs=seeds=previous=0;
#ifdef LAB_SDK72
    telemetry=(of_agc_telemetry){0};
#endif
    return OF66_OK;
}

int of66_open(uint64_t budget)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    if (active || fixed.ptr || command.ptr || work.ptr) return OF66_INVALID;
#ifndef LAB_SDK72
    if (!native_open(&recorder,pack33,sizeof pack33,3840,2160,65536)) return OF66_FAILED;
#else
    if (!recorder.ready) return OF66_INVALID;
#endif
    const struct ng_graph *g=&recorder.graph;
    size_t cmd=COMMAND_STRIDE*sizeof(uint32_t);
    if (g->fixed_bytes>16*1024*1024 || g->images_bytes>192*1024*1024 ||
        round_up(g->fixed_bytes)+round_up(g->images_bytes)+round_up(cmd)>budget)
        return OF66_INVALID;
    void *hint=(void *)(uintptr_t)(((uint64_t)g->address32_hi<<32)+0x10000000u);
    if (!acquire(&fixed,g->fixed_bytes,12,hint) || !ng_graph_reach(g,(uintptr_t)fixed.ptr) ||
        !acquire(&work,g->images_bytes,12,NULL) || !acquire(&command,cmd,12,NULL)) {
        of66_close();
        return OF66_FAILED;
    }
    active=1;
    return OF66_OK;
}

int of66_reset(void)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    if (!active || !native_reset(&recorder)) return OF66_INVALID;
    previous=0;
    return OF66_OK;
}

static int execute66(uint64_t session,uint64_t sequence,const struct ng_image *a,
                     const struct ng_image *b,const struct ng_image *out,int seed)
{
    struct batch batch=begin_batch(0);
    size_t count=0;
    int generated=0;
    unsigned reserved=NG_DONE_WORDS;
#ifdef LAB_SDK72
    /* The completion cache line has 56 unused bytes after the marker. */
    volatile uint64_t *stamp=(volatile uint64_t *)(batch.done+2);
    agc_emit_timestamp(&batch.out,(uintptr_t)stamp);
    recorder.split_stamp=seed?0:(uintptr_t)(stamp+1);
    reserved+=2*AGC_STAMP_WORDS;
#endif
    if (!native_record(&recorder,session,sequence,a,b,out,out,batch.out.at,
                       CMD_WORDS-reserved,&count,&generated) || generated==seed)
        return OF66_FAILED;
    batch.out.at+=count;
#ifdef LAB_SDK72
    agc_emit_timestamp(&batch.out,(uintptr_t)(stamp+2));
#endif
    const struct ng_graph *g=&recorder.graph;
    size_t offset=(size_t)g->ring_at+(size_t)g->place*g->ring_step;
    if (offset>g->fixed_bytes || g->ring_step>g->fixed_bytes-offset) return OF66_FAILED;
    if (seed) flush(fixed.ptr,g->fixed_bytes);
    else flush((char *)fixed.ptr+offset,g->ring_step);
    if (!send_batch(&batch) || !wait_batch(&batch))
        return unsafe_gpu?OF66_IN_FLIGHT:OF66_FAILED;
    if (!native_complete(&recorder)) return OF66_FAILED;
#ifdef LAB_SDK72
    uint64_t ns=agc_timestamp_delta(stamp[0],stamp[2])*10;
    if (seed) seed_ns=ns;
    else {
        telemetry.sequence=sequence;
        telemetry.seed_ns=seed_ns;
        seed_ns=0;
        telemetry.generation_ns=ns;
        int split=ns && stamp[0]<stamp[1] && stamp[1]<stamp[2];
        telemetry.real_ns=split?(stamp[1]-stamp[0])*10:0;
        telemetry.added_ns=split?ns-telemetry.real_ns:0;
    }
#endif
    return OF66_OK;
}

int of66_process(const of66_pair *p)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    if (!active || !pair66(p)) return OF66_INVALID;
    if (recorder.valid && (recorder.session!=p->session || recorder.sequence!=p->sequence ||
                           previous!=p->older.address)) return OF66_INVALID;
    struct ng_image a,b,out;
    unsigned w=p->older.width,h=p->older.height;
    if (ng_image_tiled(&out,NG_FMT_RGBA8,w,h) || out.bytes>p->output.bytes)
        return OF66_INVALID;
#ifdef LAB_SDK72
    if (!recorder.valid) {
        const struct ng_graph *g=&recorder.graph;
        if (!load_profile(&recorder,w,h,p->older.layout==OF_AGC_SDR8,session_flow) ||
            g->fixed_bytes>fixed.bytes || g->images_bytes>work.bytes ||
            !ng_graph_reach(g,(uintptr_t)fixed.ptr)) return OF66_FAILED;
#ifdef LAB_AGC_BARRIERS
        recorder.local_acquire=1;
#ifdef LAB_COMPARE74
        if (lab_reference74) recorder.local_acquire=0;
#endif
#endif
    }
    if (p->older.layout==OF_AGC_SDR8) {
        a=out;
    } else
#endif
    {
        if (ng_image_linear(&a,NG_FMT_RGBA16F,w,h) || a.pitch!=w)
            return OF66_INVALID;
#ifdef LAB_SDK72
        if (p->older.layout==OF_AGC_RX_FP16) {
            a.layout=NG_TILED;
            a.pitch=0;
            a.bytes=(w/128)*((h+63)/64)*65536u;
        }
#endif
    }
    if (a.bytes>p->older.bytes || a.bytes>p->newer.bytes) return OF66_INVALID;
    b=a;
    a.address=p->older.address;
    b.address=p->newer.address;
    out.address=p->output.address;
    if (!recorder.valid) {
        memset(work.ptr,0,work.bytes);
        flush(work.ptr,work.bytes);
        if (!native_place(&recorder,fixed.ptr,(uintptr_t)fixed.ptr,(uintptr_t)work.ptr))
            return OF66_FAILED;
        int status=execute66(p->session,p->sequence,&a,&a,&out,1);
        if (status) return status;
        ++seeds;
    }
    int status=execute66(p->session,p->sequence+1,&a,&b,&out,0);
    if (!status) { previous=b.address; ++pairs; }
    return status;
}
