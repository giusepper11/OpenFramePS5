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
static of_agc_config allocator;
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
    if (!allocator.allocate) return alloc(m,bytes,type,hint);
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
    return 1;
}
static int dispose(struct memory *m)
{
    if (!allocator.release) return release(m);
    if (m->ptr) allocator.release(allocator.user,m->ptr,m->bytes);
    m->ptr=NULL;
    return 1;
}
int of66_configure(const of_agc_config *c)
{
    if (active || unsafe_gpu) return OF66_INVALID;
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
    return OF66_OK;
}

int of66_open(uint64_t budget)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    if (active || fixed.ptr || command.ptr || work.ptr) return OF66_INVALID;
    if (!native_open(&recorder,pack33,sizeof pack33,3840,2160,65536)) return OF66_FAILED;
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
    if (!native_record(&recorder,session,sequence,a,b,out,out,batch.words,
                       CMD_WORDS-NG_DONE_WORDS,&count,&generated) || generated==seed)
        return OF66_FAILED;
    batch.out.at+=count;
    const struct ng_graph *g=&recorder.graph;
    size_t offset=(size_t)g->ring_at+(size_t)g->place*g->ring_step;
    if (offset>g->fixed_bytes || g->ring_step>g->fixed_bytes-offset) return OF66_FAILED;
    if (seed) flush(fixed.ptr,g->fixed_bytes);
    else flush((char *)fixed.ptr+offset,g->ring_step);
    if (!send_batch(&batch) || !wait_batch(&batch))
        return unsafe_gpu?OF66_IN_FLIGHT:OF66_FAILED;
    return native_complete(&recorder)?OF66_OK:OF66_FAILED;
}

int of66_process(const of66_pair *p)
{
    if (unsafe_gpu) return OF66_IN_FLIGHT;
    if (!active || !pair66(p)) return OF66_INVALID;
    if (recorder.valid && (recorder.session!=p->session || recorder.sequence!=p->sequence ||
                           previous!=p->older.address)) return OF66_INVALID;
    struct ng_image a,b,out;
    if (ng_image_linear(&a,NG_FMT_RGBA16F,3840,2160) || a.pitch!=3840 ||
        a.bytes>p->older.bytes || a.bytes>p->newer.bytes ||
        ng_image_tiled(&out,NG_FMT_RGBA8,3840,2160) || out.bytes>p->output.bytes)
        return OF66_INVALID;
#ifdef LAB_SDK72
    if (p->older.layout==OF_AGC_RX_FP16) {
        a.layout=NG_TILED;
        a.pitch=0;
        a.bytes=30u*34*65536;
    }
#endif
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
