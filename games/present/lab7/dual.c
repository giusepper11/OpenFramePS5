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
enum { ALIGNMENT=2*1024*1024, CAPACITY=2*BR_STRIDE };
static void *pages;
static unsigned next_frame;
static int connected;
#ifdef LAB_QUALITY15
#include "../quality.inc"
#endif
#ifdef LAB_BENCH9
static unsigned expected,repeat;
int bridge_phase(unsigned pairs,unsigned repeat_every)
{
    if (!connected || next_frame!=expected || !pairs || pairs>LAB_PAIRS) return 0;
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
    if (!viewer_device_handle() || gpu.c.device==viewer_device_handle()) return -__LINE__;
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
#ifdef LAB_GEN20
    connected=20;
#elif defined(LAB_GPU19)
    connected=19;
#elif defined(LAB_API18)
    connected=18;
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
    int rc=0;
#ifdef LAB_BENCH9
    if (id>=expected) return 0;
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
#if defined(LAB_PORTABLE17)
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
    if (!rc) rc=orbit_source(ORBIT,id);
    if (rc<0) return rc;
    if (rc) return 0;
#ifdef LAB_QUALITY15
    if (!capture15(orbit_history(id),0)) return 0;
#else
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
