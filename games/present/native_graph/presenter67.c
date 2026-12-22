/* SPDX-License-Identifier: GPL-3.0-or-later
 * Cooperating synthetic renderer. Only the runtime owns graph resources. */
#include "../gpu.h"
#ifdef LAB_SDK72
#include <openframe/agc.h>
#else
#include "runtime66.h"
#endif
#include "convert_record55.h"
#include "convert55.h"
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <ps5platform/klog.h>
#include <stdio.h>

extern int sceKernelUsleep(unsigned);
extern uint64_t sceKernelGetProcessTime(void);
enum { ALIGN=2097152, CMD_WORDS=65536, CODE_SLOT=65536, MARKER=0x7167,
       BUDGET=192*1024*1024 };
#include "memory.inc"
static struct memory command, code, sources;
static int unsafe_gpu;
#include "batch.inc"
static unsigned char *programs;
struct program { const void *data; unsigned bytes; };
#define SHADER(name) {convert55_##name,sizeof convert55_##name}
#include "programs64.inc"
static struct ng_image inputs[2],outputs[2];
static uint64_t ready[2],session;
static unsigned real_confirmed;
static uint32_t summary[3];

#ifdef LAB_ASYNC69
#include "../scene69.inc"
#elif defined(LAB_SCENE68)
#include "../scene68.inc"
#endif

#ifdef LAB_SDK72
#include "../sdk72.inc"
#define RUNTIME_STATS of_agc_stats
#define RUNTIME_MEMORY of_agc_get_stats
#else
#define RUNTIME_STATS of66_stats
#define RUNTIME_MEMORY of66_memory
#endif

int gpu_open(void)
{
#ifdef LAB_SCENE68
#ifdef LAB_ASYNC69
    if (!alloc(&sources,128u*1024*1024,3,NULL)) return __LINE__;
#endif
    return viewer_open(&dev68)?0:__LINE__;
#else
    return sceAgcInit(PS5_AGC_INIT_VERSION)?__LINE__:0;
#endif
}

int gpu_attach(void *base,unsigned stride,unsigned count)
{
    if (!base || count!=2 || stride!=32*1024*1024) return __LINE__;
    const struct ngs_header *shader=shaders[SCENE64].data;
    void *hint=(void *)(uintptr_t)(((uint64_t)shader->address32_hi<<32)+0x20000000u);
    if (!alloc(&code,8*CODE_SLOT,12,hint) ||
        !alloc(&command,COMMAND_STRIDE*sizeof(uint32_t),12,NULL)) return __LINE__;
#ifndef LAB_ASYNC69
    if (!alloc(&sources,4*stride,3,NULL)) return __LINE__;
#endif
    programs=code.ptr;
    if (load_programs64()) return __LINE__;
    for (unsigned i=0;i<2;i++) {
        inputs[i]=(struct ng_image){.address=(uintptr_t)sources.ptr+i*2*stride,.bytes=2*stride};
#ifdef LAB_TILED71
        inputs[i].width=3840;
        inputs[i].height=2160;
        inputs[i].format=NG_FMT_RGBA16F;
        inputs[i].layout=NG_TILED;
#endif
        outputs[i]=(struct ng_image){.address=(uintptr_t)base+i*stride,.bytes=stride};
    }
#ifdef LAB_SCENE68
    if (!attach68()) return __LINE__;
#endif
#ifdef LAB_SDK72
    if (!setup72()) return __LINE__;
#else
    if (of66_open(1)!=OF66_INVALID || of66_open(BUDGET-1) || of66_close() ||
        of66_open(BUDGET-1)) return __LINE__;
#endif
    RUNTIME_STATS m=RUNTIME_MEMORY();
    uint64_t runtime=m.fixed_bytes+m.work_bytes+m.command_bytes;
    uint64_t extra=runtime+sources.bytes+command.bytes+code.bytes;
    char msg[240];
    snprintf(msg,sizeof msg,"[PresentLab] runtime=%llu fixed=%llu work=%llu commands=%llu renderer=%llu endpoints=%llu nonvideo=%llu reopened=1\n",
        (unsigned long long)runtime,(unsigned long long)m.fixed_bytes,(unsigned long long)m.work_bytes,
        (unsigned long long)m.command_bytes,(unsigned long long)(command.bytes+code.bytes),
        (unsigned long long)sources.bytes,(unsigned long long)extra);
    sceKernelDebugOutText(0,msg);
    return extra<BUDGET?0:__LINE__;
}

void gpu_memory63(uint64_t bytes[4])
{
    RUNTIME_STATS m=RUNTIME_MEMORY();
    bytes[0]=m.fixed_bytes+m.work_bytes;
    bytes[1]=sources.bytes;
    bytes[2]=m.command_bytes+command.bytes+code.bytes;
    bytes[3]=bytes[0]+bytes[1]+bytes[2];
}

int gpu_source(unsigned scene,unsigned id)
{
    if (scene!=ORBIT || id>LAB_PAIRS || unsafe_gpu) return __LINE__;
    if (!id) {
#ifdef LAB_SDK72
        if (of_agc_enable(1)) return __LINE__;
#else
        if (of66_reset()) return __LINE__;
#endif
        ++session;
        ready[0]=ready[1]=UINT64_MAX;
        real_confirmed=0;
    }
#ifdef LAB_SCENE68
    int rc=source68(scene,id);
    if (rc) return rc;
#else
    uint32_t *clock=(uint32_t *)(programs+7*CODE_SLOT+512);
    *clock=id;
    flush(clock,64);
    struct batch batch=begin_batch(0);
    const struct ng_image tick={.address=(uintptr_t)clock,.bytes=4};
    const struct ng_image *views[]={inputs+id%2,&tick};
    if (!dispatch64(&batch.out,SCENE64,0,views,2) || !send_batch(&batch) || !wait_batch(&batch))
        return unsafe_gpu?-__LINE__:__LINE__;
#endif
    ready[id%2]=id;
    return 0;
}

void confirmed67(unsigned slot) { real_confirmed=slot==0; }

#ifndef LAB_SDK72
static of66_surface surface(const struct ng_image *im,int output)
{
    return (of66_surface){im->address,im->bytes,3840,2160,output?0:3840*8,
        output?OF66_TILED_64KB_RX_PQ10:OF66_LINEAR_RGBA16F};
}

#endif
int gpu_render(const lab_frame *f)
{
    if (!f || unsafe_gpu || f->b>LAB_PAIRS || f->slot!=(unsigned)(f->kind==MID) ||
        (f->kind==MID?f->b==0 || f->a!=f->b-1:f->kind!=REAL || f->a!=f->b) ||
        ready[f->a%2]!=f->a || ready[f->b%2]!=f->b) return __LINE__;
    const struct ng_image *a=inputs+f->a%2,*b=inputs+f->b%2,*out=outputs+f->slot;
    struct batch check=begin_batch(0);
    if (f->kind==MID) {
#ifdef LAB_SDK72
        int status=generate72(f->a);
        real_confirmed=0;
        if (status==OF_AGC_IN_FLIGHT) { unsafe_gpu=1; return -__LINE__; }
#else
        of66_pair pair={surface(a,0),surface(b,0),surface(out,1),session,f->a,1,1,real_confirmed};
        real_confirmed=0;
        if (!f->a) {
            of66_pair busy=pair;
            busy.output_retired=0;
            if (of66_process(&busy)!=OF66_INVALID) return __LINE__;
        }
        int status=of66_process(&pair);
        if (status==OF66_IN_FLIGHT) { unsafe_gpu=1; return -__LINE__; }
#endif
        if (status) return __LINE__;
    } else if (!record_conversion(NATIVE_CONVERT55_OUT,b,out,0,&check.out)) return __LINE__;
    if (!summary64(&check.out,check.done,a,b,out) || !send_batch(&check) || !wait_batch(&check))
        return unsafe_gpu?-__LINE__:__LINE__;
    flush(report64,64);
    memcpy(summary,report64,sizeof summary);
#ifdef LAB_SCENE68
    unsigned peak=summary[1]>>8;
    if (peak>peak68[f->slot]) peak68[f->slot]=peak;
    summary[1]&=7;
#endif
    return 0;
}

const uint32_t *gpu_summary(void) { return summary; }
void gpu_detach(void) { }
void gpu_close(void)
{
    RUNTIME_STATS m=RUNTIME_MEMORY();
#ifdef LAB_SCENE68
    char result[160];
#ifdef LAB_ASYNC69
    uint64_t samples=m.pairs?m.pairs:1;
    snprintf(result,sizeof result,"[PresentLab] source_observed_us=%llu fence_wait_us=%llu before_confirm=%u\n",
        (unsigned long long)(source_us69/samples),(unsigned long long)(wait_us69/samples),early69);
    sceKernelDebugOutText(0,result);
#endif
    snprintf(result,sizeof result,"[PresentLab] viewer_live=%llu viewer_peak=%llu real_peak_pq=%u mid_peak_pq=%u\n",
        (unsigned long long)viewer_bytes(0),(unsigned long long)viewer_bytes(1),peak68[0],peak68[1]);
    sceKernelDebugOutText(0,result);
    if (!unsafe_gpu) close68();
#endif
#ifdef LAB_SDK72
    int ok=!unsafe_gpu && !of_agc_shutdown() && !live72;
#else
    int ok=!unsafe_gpu && !of66_close();
#endif
    ok=ok && release(&sources) && release(&command) && release(&code);
    char msg[160];
    snprintf(msg,sizeof msg,"[PresentLab] runtime_pairs=%llu seeds=%llu released=%d\n",
        (unsigned long long)m.pairs,(unsigned long long)m.seeds,ok);
    sceKernelDebugOutText(0,msg);
}
