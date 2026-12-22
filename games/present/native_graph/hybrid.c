/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private Lab 14 presenter. RADV owns AGC initialization for the process.
 * Only pre/post conversion uses Vulkan. Each submission retires before the
 * next API touches the imported linear surfaces. */
#define VK_NO_PROTOTYPES
#include "../ngp.h"
#include "import_slot.h"
#include "recorder.h"
#include <ps5platform/agc.h>
#include <ps5platform/kernel.h>
#include <string.h>
#include "agc_private.h"
#include "lab_ngp_input.h"
#include "lab_ngp_tiled.h"

extern int sceKernelUsleep(unsigned);
#ifdef LAB_AGC_V2
#include "timing.h"
struct agc_sample agc_time;
#endif
enum { ALIGN=2097152, CMD_WORDS=65536, MARKER=0x7151 };
#include "device.inc"

#define REQUIRE(x) do { if (!(x)) return __LINE__; } while (0)
static const VkDescriptorSetLayoutBinding slots[]={
    {0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
    {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
static const VkFormat formats[]={VK_FORMAT_UNDEFINED,VK_FORMAT_UNDEFINED};
static const uint32_t sizes[]={0,0};
static const struct shader input={"input",lab_ngp_input,sizeof lab_ngp_input,slots,2,{16,16,1},formats,sizes};
static const struct shader output={"output",lab_ngp_tiled,sizeof lab_ngp_tiled,slots,2,{8,8,1},formats,sizes};
static unsigned flow=50;
#ifdef LAB_GRAPH50
#include "lab_ngp_input1080.h"
#include "lab_ngp_input1440.h"
#include "lab_ngp_tiled1080.h"
#include "lab_ngp_tiled1440.h"
#define GRAPH_SHADER(name,group) {#name,lab_ngp_##name,sizeof lab_ngp_##name,slots,2,{group,group,1},formats,sizes}
static const struct shader in_hd=GRAPH_SHADER(input1080,16),in_qhd=GRAPH_SHADER(input1440,16);
static const struct shader out_hd=GRAPH_SHADER(tiled1080,8),out_qhd=GRAPH_SHADER(tiled1440,8);
#undef GRAPH_SHADER
static unsigned graph_height=2160;
#endif
static struct {
    struct radv_context *c;
    PFN_vkGetDeviceProcAddr get;
    PFN_vkCmdBindPipeline pipeline;
    PFN_vkCmdBindDescriptorSets sets;
    PFN_vkCmdDispatch dispatch;
    struct radv_pass in[2],out;
    struct radv_resource buffers[3];
    struct ng_image images[3];
    int seed,pending;
} g;

uint64_t agc_bytes(void)
{
    return fixed.bytes+work.bytes+video.bytes+command.bytes;
}

void ngp_close(void)
{
    if (!g.c || unsafe_gpu) return;
    for (unsigned i=0;i<2;i++) radv_retire(g.c,g.in+i);
    radv_retire(g.c,&g.out);
    for (unsigned i=0;i<3;i++) radv_release(g.c,g.buffers+i);
    release(&command);
    release(&video);
    release(&work);
    release(&fixed);
    memset(&g,0,sizeof g);
}

int ngp_open(struct radv_context *c,PFN_vkGetDeviceProcAddr get)
{
    REQUIRE(c && get && !g.c && !unsafe_gpu);
    g.c=c;
    g.get=get;
    g.pipeline=(PFN_vkCmdBindPipeline)get(c->device,"vkCmdBindPipeline");
    g.sets=(PFN_vkCmdBindDescriptorSets)get(c->device,"vkCmdBindDescriptorSets");
    g.dispatch=(PFN_vkCmdDispatch)get(c->device,"vkCmdDispatch");
    PFN_vkGetMemoryHostPointerPropertiesEXT query=(PFN_vkGetMemoryHostPointerPropertiesEXT)
        get(c->device,"vkGetMemoryHostPointerPropertiesEXT");
    REQUIRE(g.pipeline && g.sets && g.dispatch && query);
    const void *pack=flow==50?pack50:flow==33?pack33:pack25;
    size_t bytes=flow==50?sizeof pack50:flow==33?sizeof pack33:sizeof pack25;
    unsigned w=3840,h=2160;
    const struct shader *pre=&input,*post=&output;
#ifdef LAB_GRAPH50
    w=graph_height*16/9;
    h=graph_height;
    if (h==1080) {
        pack=pack1080; bytes=sizeof pack1080; pre=&in_hd; post=&out_hd;
    } else if (h==1440) {
        pack=pack1440; bytes=sizeof pack1440; pre=&in_qhd; post=&out_qhd;
    }
#endif
    REQUIRE(native_open(&recorder,pack,bytes,w,h,65536));
    struct ng_graph *graph=&recorder.graph;
    REQUIRE(graph->fixed_bytes<=16*1024*1024 && graph->images_bytes<=256*1024*1024);
    REQUIRE(alloc(&fixed,graph->fixed_bytes,12,
        (void *)(uintptr_t)(((uint64_t)graph->address32_hi<<32)+0x10000000u)));
    REQUIRE(ng_graph_reach(graph,(uintptr_t)fixed.ptr));
    REQUIRE(alloc(&work,graph->images_bytes,12,NULL));
    REQUIRE(alloc(&command,CMD_WORDS*4+64,12,NULL));
    struct ng_image frame;
#ifdef LAB_AGC_TILED
    REQUIRE(!ng_image_tiled(&frame,NG_FMT_RGBA8,3840,2160));
#else
    REQUIRE(!ng_image_linear(&frame,NG_FMT_RGBA8,w,h) && frame.pitch==w);
#endif
    size_t stride=round_up(frame.bytes);
    REQUIRE(alloc(&video,3*stride,3,NULL));
    for (unsigned i=0;i<3;i++) {
        void *base=(char *)video.ptr+i*stride;
        g.images[i]=frame;
        g.images[i].address=(uintptr_t)base;
        REQUIRE(radv_import_slot(c,g.buffers+i,base,stride,query));
    }
    for (unsigned i=0;i<2;i++) REQUIRE(!radv_compile(c,pre,g.in+i));
    REQUIRE(!radv_compile(c,post,&g.out));
    g.seed=1;
    return 0;
}

int ngp_flow(unsigned next)
{
#ifdef LAB_GRAPH50
    if (!g.c || unsafe_gpu || g.pending || (next!=2160 && next!=1440 && next!=1080)) return 0;
    if (flow==33 && graph_height==next) return 1;
    graph_height=next;
    next=33;
#else
    if (!g.c || unsafe_gpu || g.pending || (next!=50 && next!=33 && next!=25)) return 0;
    if (flow==next) return 1;
#endif
    struct radv_context *c=g.c;
    PFN_vkGetDeviceProcAddr get=g.get;
    ngp_close();
    flow=next;
    return !ngp_open(c,get);
}

static int convert(VkCommandBuffer cmd,struct radv_pass *pass,
                   const struct radv_resource *src,const struct radv_resource *dst)
{
    struct radv_resource pair[]={*src,*dst};
    if (!radv_bind(g.c,pass,pair,2)) return 0;
    g.pipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->pipeline);
    g.sets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->layout,0,1,&pass->set,0,NULL);
#ifdef LAB_GRAPH50
    if (pass!=&g.out) g.dispatch(cmd,graph_height/9,(graph_height+15)/16,1);
    else
#endif
    g.dispatch(cmd,240,135,1);
    return 1;
}

int agc_prepare(VkCommandBuffer cmd,const struct final_surface *a,const struct final_surface *b)
{
    if (!cmd || !g.c || g.pending || unsafe_gpu || !ngp_adjacent(a,b) || a->width!=1920 ||
        !ngp_usable(a,g.c->device) || !ngp_usable(b,g.c->device) ||
        a->resource->buffer==b->resource->buffer) return 0;
    if (!recorder.valid || recorder.session!=a->session || recorder.sequence!=a->sequence) g.seed=1;
    if (g.seed) {
        if (!native_reset(&recorder)) return 0;
        memset(work.ptr,0,work.bytes);
        flush(work.ptr,work.bytes);
        if (!native_place(&recorder,fixed.ptr,(uintptr_t)fixed.ptr,(uintptr_t)work.ptr)) return 0;
        if (!convert(cmd,g.in,a->resource,&g.buffers[a->sequence%2])) return 0;
    }
    return convert(cmd,g.in+1,b->resource,&g.buffers[b->sequence%2]);
}

int agc_generate(const struct final_surface *a,const struct final_surface *b)
{
    const struct ng_image *x=&g.images[a->sequence%2],*y=&g.images[b->sequence%2];
    if ((g.seed && !submit(a->session,a->sequence,x,x,g.images+2,0)) ||
        !submit(b->session,b->sequence,x,y,g.images+2,1))
        return unsafe_gpu?-__LINE__:__LINE__;
#ifdef LAB_AGC_V3
    /* Command counts describe the generating submission, excluding seed. */
    agc_time.dispatches=recorder.stats.dispatches;
    agc_time.barriers=recorder.stats.barriers;
    agc_time.flushes=recorder.stats.flushes;
    agc_time.words=recorder.stats.words;
#ifdef LAB_HOST
    REQUIRE(agc_time.gpu_ticks==(g.seed?2000u:1000u));
#endif
#endif
    g.pending=1;
    return 0;
}

int ngp_record(VkCommandBuffer cmd,const struct final_surface *a,
               const struct final_surface *b,const struct radv_resource *dst)
{
    REQUIRE(g.pending && ngp_adjacent(a,b) && recorder.session==b->session &&
            recorder.sequence==b->sequence && dst && dst->buffer!=a->resource->buffer &&
            dst->buffer!=b->resource->buffer && convert(cmd,&g.out,g.buffers+2,dst));
    return 0;
}

void ngp_reset(void) { g.seed=1; g.pending=0; }
int ngp_complete(void)
{
    REQUIRE(g.pending && !unsafe_gpu);
    g.pending=g.seed=0;
    return 0;
}
