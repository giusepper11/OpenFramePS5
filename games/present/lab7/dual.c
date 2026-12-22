/* A separate translation unit owns the producer instance, device and queue.
 * Only the two linear host regions are imported by both devices. */
#ifndef LAB_RENDERER8
#undef LAB_VIEWER
#endif
#undef LAB_NGP
#define BR_PRODUCER
#define lab_blend orbit_unused_blend
#define gpu_open orbit_open
#define gpu_attach orbit_attach
#define gpu_import_history orbit_import_history
#define gpu_history orbit_history
#define gpu_source orbit_source
#define gpu_render orbit_render
#define gpu_detach orbit_detach
#define gpu_close orbit_close
#include "../gpu.c"
#include <stdlib.h>
#ifndef LAB_HOST
#include <ps5platform/kernel.h>
static int64_t physical=-1;
#endif

extern const void *viewer_device_handle(void);
enum { ALIGNMENT=2*1024*1024,
#ifdef LAB_DISPLAY25
       CAPACITY=2*BR_STRIDE+4*ALIGNMENT
#else
       CAPACITY=2*BR_STRIDE
#endif
};
static void *pages;
static unsigned next_frame;
static int connected;
#ifdef LAB_LOAD49
#include "lab_load49.h"
#ifdef LAB_CONT52
#include "../load52.h"
#endif
#ifdef LAB_HOST
#include <time.h>
static uint64_t load49_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000000+ts.tv_nsec/1000;
}
#else
extern uint64_t sceKernelGetProcessTime(void);
#define load49_now sceKernelGetProcessTime
#endif

enum { LOAD49_GROUPS=6144, LOAD49_LOCAL=64, LOAD49_PROBE=2048, LOAD49_MAX=24576, LOAD49_SCALE=1024 };
static struct radv_pass load49_pass;
static struct radv_resource load49_work;
static unsigned load49_target,load49_rounds;
static uint64_t load49_rate;
static const VkDescriptorSetLayoutBinding load49_binding={
    .binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,
    .stageFlags=VK_SHADER_STAGE_COMPUTE_BIT
};
static const VkFormat load49_format=VK_FORMAT_UNDEFINED;
static const uint32_t load49_bytes=(1+LOAD49_GROUPS*LOAD49_LOCAL)*sizeof(uint32_t);
static const struct shader load49_shader={"load49",lab_load49,sizeof lab_load49,
    &load49_binding,1,{LOAD49_LOCAL,1,1},&load49_format,&load49_bytes};

int bridge_target49(unsigned target_us)
{
    if (target_us && target_us!=20000 && target_us!=24000 && target_us!=27000 &&
        target_us!=25000 && target_us!=30000 && target_us!=32000) return 0;
    load49_target=target_us;
    load49_rounds=0;
    load49_rate=0;
    return 1;
}

unsigned bridge_load49_rounds(void) { return load49_rounds; }

static int load49_open(void)
{
    return !radv_compile(&gpu.c,&load49_shader,&load49_pass) &&
        !radv_allocate(&gpu.c,&load49_work,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                       (VkExtent3D){0},load49_bytes) &&
        radv_bind(&gpu.c,&load49_pass,&load49_work,1);
}

static int load49_dispatch(unsigned id,uint64_t draw_begin)
{
    uint64_t begin=load49_now(),draw=begin-draw_begin;
    load49_rounds=0;
    if (!load49_target || draw>=load49_target) return 0;

    /* Use the seed as a small probe. Keep adjusting to the observed
     * compute throughput and Hangar draw time. */
    uint64_t wanted=load49_target-draw;
    uint64_t rounds=load49_rate?wanted*LOAD49_SCALE/load49_rate:LOAD49_PROBE;
    (void)id;
    if (!rounds) return 0;
    uint32_t work=rounds>LOAD49_MAX?LOAD49_MAX:(uint32_t)rounds;
    VkCommandBuffer cmd=gpu.producer.cmd;
    OK(gpu.ResetCommandBuffer(cmd,0));
    VkCommandBufferBeginInfo info={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    OK(gpu.BeginCommandBuffer(cmd,&info));
    gpu.CmdUpdateBuffer(cmd,load49_work.buffer,0,sizeof work,&work);
    VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
    gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                           0,1,&barrier,0,NULL,0,NULL);
    gpu.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,load49_pass.pipeline);
    gpu.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,load49_pass.layout,
                               0,1,&load49_pass.set,0,NULL);
    gpu.CmdDispatch(cmd,LOAD49_GROUPS,1,1);
    OK(gpu.EndCommandBuffer(cmd));
    int rc=submit_and_wait(cmd,&gpu.producer);
    if (rc) return rc;

    uint64_t rate=(load49_now()-begin)*LOAD49_SCALE/work;
    if (!rate) rate=1;
    load49_rate=load49_rate?(7*load49_rate+rate)/8:rate;
    load49_rounds=work;
    return 0;
}
#endif
#ifdef LAB_REPLAY32
#include <stdio.h>
#include <string.h>
#include "../variable.h"
static uint32_t *images;
static unsigned grids32[RATE_TOTAL+1];

static unsigned replay_step=1;
unsigned replay_grid(unsigned id) { return grids32[id*replay_step]; }

#ifdef LAB_VISUAL33
#include "../../display_pattern.h"
static unsigned garage;
int visual33_score(visual33_stats *s,unsigned id,const uint32_t *out,unsigned sig)
{
    if (id!=s->frames+1 || id>RATE_TOTAL/replay_step) return 0;
    unsigned hash=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        hash=(hash^out[display_tile(x,y,LAB_COLS)])*16777619u;
    if (hash!=sig) return 0;
    const uint32_t *a=images+(id-1)*replay_step*LAB_W*LAB_H;
    const uint32_t *b=a+replay_step*LAB_W*LAB_H;
    for (unsigned y=4;y<LAB_H;y+=8) for (unsigned x=4;x<LAB_W;x+=8) {
        unsigned i=y*LAB_W+x;
        visual33_sample(s,garage,x,y,a[i],b[i],out[display_tile(x,y,LAB_COLS)],
                        replay_step==2?a+LAB_W*LAB_H+i:NULL);
    }
    s->frames++;
    return 1;
}
#endif

int replay_load(unsigned clip)
{
#ifdef LAB_VISUAL33
    if (clip>3) return 0;
    replay_step=clip>=2?2:1;
    clip%=2;
    garage=clip;
#endif
    if (clip>1) return 0;
#ifdef LAB_HOST
    const char *path=getenv(clip?"OF_CLIP1":"OF_CLIP0");
#else
    const char *path=clip?"/app0/clip1.bgra":"/app0/clip0.bgra";
#endif
    if (!images) images=malloc((RATE_TOTAL+1)*BR_BYTES);
    if (!images || !path) return 0;
    FILE *file=fopen(path,"rb");
    if (!file) return 0;
    unsigned char extra;
    int ok=fread(images,BR_BYTES,RATE_TOTAL+1,file)==RATE_TOTAL+1 &&
           fread(&extra,1,1,file)==0 && feof(file) && !ferror(file);
    if (fclose(file) || !ok) return 0;
    for (unsigned i=0;i<=RATE_TOTAL;i++) {
        const uint32_t *src=images+i*LAB_W*LAB_H;
        unsigned hash=2166136261u;
        for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
            hash=(hash^src[y*LAB_W+x])*16777619u;
        grids32[i]=hash;
    }
    return 1;
}
#endif
#ifdef LAB_CAPTURE23
#include "../../drift-gate/live.h"
#include <string.h>
#ifdef LAB_HOST
#include <time.h>
#else
extern uint64_t sceKernelGetProcessTime(void);
#endif
static drift_live drift;
static unsigned application=21,grids[BR_COUNT];
static uint64_t first_capture,last_capture;
void bridge_application(unsigned lab)
{
    application=lab;
    first_capture=last_capture=0;
    drift_live_start(&drift);
}
unsigned bridge_grid(unsigned id) { return grids[id]; }
unsigned bridge_captured(void) { return drift.sequence; }
unsigned bridge_ticks(void) { return drift.game.tick; }
uint64_t bridge_span(void) { return last_capture-first_capture; }
static uint64_t capture_time(void)
{
#ifdef LAB_HOST
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
#else
    return sceKernelGetProcessTime();
#endif
}
static int capture_frame(void *slot,const uint32_t *pixels,unsigned id,uint64_t timestamp)
{
    if (id!=next_frame || id>=BR_COUNT || (id && timestamp<=last_capture)) return 0;
    if (!id) first_capture=timestamp;
    last_capture=timestamp;
    unsigned hash=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        hash=(hash^pixels[y*LAB_W+x])*16777619u;
    grids[id]=hash;
    memcpy(slot,pixels,BR_BYTES);
    __asm__ volatile("mfence" ::: "memory");
    return 1;
}
#endif
#ifdef LAB_REFERENCE27
#include <string.h>
#include "../fraction.inc"
#endif
#ifdef LAB_QUALITY15
#include "../quality.inc"
#endif
#ifdef LAB_BENCH9
static unsigned expected,repeat;
#ifdef LAB_DISPLAY25
#include <openframe/display.h>
int bridge_extent(unsigned width,unsigned height)
{
    if (!connected || next_frame!=expected || !of_display_supported(width,height,60) ||
        !viewer_extent(width,height)) return 0;
    source_width=width;
    return 1;
}
#endif
int bridge_phase(unsigned pairs,unsigned repeat_every)
{
    if (!connected || next_frame!=expected || !pairs || pairs>LAB_PAIRS) return 0;
#ifdef LAB_REFERENCE27
    if (pairs>48) return 0;
#endif
    next_frame=0;
    expected=pairs+1;
    repeat=repeat_every;
    return 1;
}
#endif

int bridge_connect(void)
{
    int rc=orbit_open();
    if (rc) return -rc;
#ifdef LAB_NATIVE56
    if (!gpu.c.device) return -__LINE__;
#else
    if (!viewer_device_handle() || gpu.c.device==viewer_device_handle()) return -__LINE__;
#endif
#ifdef LAB_LOAD49
    if (!load49_open()) return -__LINE__;
#endif
#ifdef LAB_HOST
    if (posix_memalign(&pages,ALIGNMENT,CAPACITY)) return -__LINE__;
#else
    if (sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),CAPACITY,
                                      ALIGNMENT,3,&physical)) return -__LINE__;
    void *base=NULL;
    if (sceKernelMapDirectMemory(&base,CAPACITY,0x33,0,physical,ALIGNMENT)) return -__LINE__;
    pages=base;
#endif
    rc=orbit_import_history(pages,BR_STRIDE);
    if (rc) return -rc;
#ifdef LAB_DISPLAY25
    /* Reserve separate aligned source and width buffers on the producer.
     * Only the first two frame slots are shared with the presenter. */
    char *scratch=(char *)pages+2*BR_STRIDE;
    VkBufferUsageFlags usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkMemoryPropertyFlags memory=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!radv_import_usage(&gpu.c,&compact_source,scratch,3*ALIGNMENT,
                           gpu.GetMemoryHostPointerPropertiesEXT,usage,memory) ||
        !radv_import_usage(&gpu.c,&gpu.clock,scratch+3*ALIGNMENT,ALIGNMENT,
                           gpu.GetMemoryHostPointerPropertiesEXT,usage,memory)) return -__LINE__;
    connected=25;
#elif defined(LAB_CAPTURE23)
    connected=23;
#elif defined(LAB_VARIABLE30)
    connected=30;
#elif defined(LAB_DEADLINE29)
    connected=29;
#elif defined(LAB_GEN20)
    connected=20;
#elif defined(LAB_GPU19)
    connected=19;
#elif defined(LAB_API18)
    connected=18;
#elif defined(LAB_X2_28)
    connected=28;
#elif defined(LAB_REFERENCE27)
    connected=27;
#elif defined(LAB_MULTI26)
    connected=26;
#elif defined(LAB_PORTABLE17)
    connected=17;
#elif defined(LAB_INTEGRATED16)
    connected=16;
#elif defined(LAB_QUALITY15)
    connected=15;
#elif defined(LAB_FLOW14)
    connected=14;
#elif defined(LAB_RECOVERY13)
    connected=13;
#elif defined(LAB_GUARD12)
    connected=12;
#elif defined(LAB_ADAPTIVE11)
    connected=11;
#elif defined(LAB_LATENCY10)
    connected=10;
#elif defined(LAB_BENCH9)
    connected=9;
#elif defined(LAB_RENDERER8)
    connected=8;
#else
    connected=7;
#endif
    return connected;
}

int bridge_mode(void) { return connected; }
void *bridge_pages(void) { return pages; }

int bridge_receive(unsigned id,void *target)
{
    if (!connected || id!=next_frame || id>=BR_COUNT ||
        target!=(char *)pages+(id%2)*BR_STRIDE) return 0;
#ifdef LAB_CONT52
    if (id > LAB_WINDOWS52 * 60u) return 0;
    load49_target=lab_target52(id);
#endif
    int rc=0;
#ifdef LAB_LOAD49
    uint64_t draw_begin=load49_now();
#endif
#ifdef LAB_BENCH9
    if (id>=expected) return 0;
#ifdef LAB_REPLAY32
    if (!images || id>RATE_TOTAL/replay_step) return 0;
    memcpy(target,images+id*replay_step*LAB_W*LAB_H,BR_BYTES);
    __asm__ volatile("mfence" ::: "memory");
    ++next_frame;
    return 1;
#endif
#ifdef LAB_CAPTURE23
    if (application>=22) {
        uint64_t timestamp=application==23?capture_time():((uint64_t)id*1000000+29)/30;
        if (!drift_live_frame(&drift,timestamp,capture_frame,target)) return 0;
        ++next_frame;
        return 1;
    }
#endif
#ifdef LAB_QUALITY15
    if (id) {
        hangar_tick(id*step15-step15/2);
        for (unsigned profile=1;profile<=3;profile+=2) {
            viewer_lighting(profile);
            rc=orbit_source(ORBIT,id);
            if (rc) return rc<0?rc:0;
            if (!capture15(orbit_history(id),profile)) return 0;
        }
    }
    hangar_tick(id*step15);
#endif
    /* Extra full render and fence, same camera and destination, no publication. */
#ifdef LAB_DISPLAY25
    for (unsigned pass=1;pass<repeat && !rc;pass++) rc=orbit_source(ORBIT,id);
#elif defined(LAB_PORTABLE17)
    /* Lab 17 simulates late publication in the producer, independent of GPU cost. */
    (void)repeat;
#else
#if defined(LAB_RECOVERY13) || defined(LAB_FLOW14)
    if (repeat==300) {
        unsigned tick=id%300;
        if (tick>=61 && tick<=180) rc=orbit_source(ORBIT,id);
    } else
#endif
    if (id && repeat && id%repeat==0) rc=orbit_source(ORBIT,id);
#endif
#endif
#ifdef LAB_REFERENCE27
    if (id) {
        if (id>1) memcpy(samples27[0],samples27[factor27],sizeof samples27[0]);
        for (unsigned part=1;part<=factor27 && !rc;part++) rc=capture27(id,part);
    } else rc=capture27(0,0);
#else
    if (!rc) rc=orbit_source(ORBIT,id);
#endif
#ifdef LAB_LOAD49
    if (!rc) rc=load49_dispatch(id,draw_begin);
#endif
    if (rc<0) return rc;
    if (rc) return 0;
#ifdef LAB_QUALITY15
    if (!capture15(orbit_history(id),0)) return 0;
#elif !defined(LAB_REFERENCE27)
    if (!orbit_history(id)) return 0;
#endif
#ifndef LAB_RENDERER8
    const uint32_t *p=target;
    uint32_t marker=0xff290000u|id;
    if (p[0]!=marker || p[LAB_W/2]!=marker || p[LAB_W*LAB_H-1]!=marker) return 0;
#endif
    next_frame++;
    return 1;
}

int bridge_finish(void)
{
#ifdef LAB_BENCH9
    return connected && expected && next_frame==expected;
#else
    return connected && next_frame==BR_COUNT;
#endif
}

void bridge_close(void)
{
#ifdef LAB_REPLAY32
    free(images);
    images=NULL;
#endif
#ifdef LAB_LOAD49
    radv_retire(&gpu.c,&load49_pass);
    radv_release(&gpu.c,&load49_work);
#endif
    orbit_close();
#ifdef LAB_HOST
    free(pages);
#else
    if (pages && sceKernelMunmap(pages,CAPACITY)) return;
    if (physical>=0) sceKernelReleaseDirectMemory(physical,CAPACITY);
#endif
    pages=NULL;
    connected=0;
}
