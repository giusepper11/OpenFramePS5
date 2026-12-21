/* Exercise the actual app loop with simulated display, GPU and worker events.
 * No console SDK, Vulkan driver, sleep or physical scanout required. */
#include "gpu.h"
#include "producer.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
enum fault {
    NORMAL, DELAY, REJECT, STALE, QUERY_ERROR, GPU_TIMEOUT, PRODUCER_TIMEOUT,
    JOIN_FAILURE, BLANK_TIMEOUT, UNREGISTER_ERROR, CLOSE_ERROR, UNMAP_ERROR, CASES
};
static struct {
    enum fault fault;
    unsigned target, buffers, submissions, confirmed, polls, timeouts;
    int displayed, queued, retained, complete, failed;
    unsigned tag, previous, delayed;
    uint64_t clock;
    char trace[32];
} sim;
static jmp_buf finished;
static unsigned char mapping[4*10*1024*1024];

static void event(char code)
{
    size_t n=strlen(sim.trace);
    REQUIRE(n+1<sizeof sim.trace);
    sim.trace[n]=code;
    sim.trace[n+1]=0;
}
static int fault_is(enum fault fault)
{
    return sim.buffers==sim.target && sim.fault==fault;
}
static void sceKernelDebugOutText(int channel,const char *text)
{
    (void)channel;
    sim.timeouts+=strstr(text,"timeout expected=")!=NULL;
    sim.retained+=strstr(text,"retaining mappings")!=NULL;
    sim.complete+=strstr(text,"COMPLETE requesting")!=NULL;
    sim.failed+=strstr(text,"FAIL requesting")!=NULL;
}
enum { PS5_VIDEO_OUT_USER_SYSTEM=255, PS5_VIDEO_OUT_FLIP_VSYNC=1,
       PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR=1, PS5_VIDEO_OUT_TILING_64KB_R_X=2 };
struct ps5_video_out_buffer { void *data; };
#define sceVideoOutOpen(...) 1
#define sceKernelAllocateDirectMemory(...) 0
#define sceKernelMapDirectMemory(base,...) (*(base)=mapping,0)
#define sceVideoOutSetFlipRate(...) 0
#define sceVideoOutSetBufferAttribute2(attr,...) ((void)(attr))
#define sceVideoOutRegisterBuffers2(video,set,start,buffers,...) ((void)(buffers),0)
static int sceVideoOutSubmitFlip(int video,int slot,unsigned mode,unsigned tag)
{
    (void)video; (void)mode;
    REQUIRE(!sim.tag);
    if (slot<0) event('B');
    else {
        REQUIRE(slot!=sim.displayed);
        if (++sim.submissions==2 && fault_is(REJECT)) return -1;
    }
    sim.tag=tag;
    sim.queued=slot;
    sim.polls=0;
    return 0;
}
static int sceVideoOutGetFlipStatus(int video,uint64_t *status)
{
    (void)video;
    REQUIRE(sim.tag);
    ++sim.polls;
    if (sim.queued<0 && fault_is(BLANK_TIMEOUT)) return -1;
    if (sim.queued>=0 && sim.submissions==2) {
        if (fault_is(QUERY_ERROR)) return -1;
        if (fault_is(STALE) || (fault_is(DELAY) && sim.polls<2000)) {
            ++sim.delayed;
            status[3]=sim.previous;
            return 0;
        }
    }
    sim.displayed=sim.queued;
    status[3]=sim.previous=sim.tag;
    status[1]=++sim.clock;
    sim.tag=0;
    if (sim.displayed<0) event('b');
    else ++sim.confirmed;
    return 0;
}
#define sceVideoOutUnregisterBuffers(...) (event('U'),-fault_is(UNREGISTER_ERROR))
#define sceVideoOutClose(...) (event('C'),-fault_is(CLOSE_ERROR))
#define sceKernelMunmap(...) (event('M'),-fault_is(UNMAP_ERROR))
#define sceKernelReleaseDirectMemory(...) (event('R'),0)
#define lab_check(...) 1
#define lab_overlay(dst,session) ((void)(dst))
#define LAB_TEST_PLATFORM
#define main present_main
#include "app.c"
#undef main

int sceSystemServiceLoadExec(const char *path,const char *const args[])
{
    REQUIRE(!strcmp(path,"exit") && !args);
    longjmp(finished,1);
}
int sceKernelUsleep(unsigned us) { sim.clock+=us; return 0; }
uint64_t sceKernelGetProcessTime(void) { return ++sim.clock; }
int sceUserServiceInitialize(const void *p) { (void)p; return 0; }
int sceUserServiceGetInitialUser(int *id) { *id=1; return 0; }
int scePadInit(void) { return -1; }
int scePadOpen(int a,int b,int c,const void *d) { (void)a;(void)b;(void)c;(void)d;return -1; }
int scePadReadState(int pad,void *out) { (void)pad;(void)out;return -1; }
int scePadClose(int pad) { (void)pad;return 0; }
int gpu_open(void) { return 0; }
int gpu_attach(void *base,unsigned stride,unsigned count)
{
    REQUIRE(base==mapping && stride==STRIDE && count*stride<=sizeof mapping);
    sim.buffers=count;
    sim.displayed=-1;
    sim.submissions=sim.confirmed=0;
    sim.trace[0]=0;
    return 0;
}
int gpu_render(const lab_frame *f)
{
    REQUIRE(!sim.tag && (int)f->slot!=sim.displayed);
    return fault_is(GPU_TIMEOUT) && sim.confirmed==1 ? -1 : 0;
}
void gpu_detach(void) { event('D'); }
void gpu_close(void) { event('G'); }
int producer_start(producer *p) { (void)p; return 1; }
int producer_wait(producer *p,unsigned id)
{
    if (fault_is(PRODUCER_TIMEOUT) && sim.confirmed==1) { p->error=-1; return 0; }
    p->produced[id]=sim.clock;
    return 1;
}
void producer_release(producer *p,unsigned id) { (void)p; (void)id; }
int producer_stop(producer *p) { (void)p; return !fault_is(JOIN_FAILURE); }

static void check(unsigned buffers,enum fault fault)
{
    memset(&sim,0,sizeof sim);
    sim.target=buffers;
    sim.fault=fault;
    if (!setjmp(finished)) present_main();
    int ok=fault==NORMAL || fault==DELAY;
    REQUIRE(sim.complete==ok && sim.failed==!ok);
    REQUIRE(sim.buffers==(ok?4:buffers));
    if (fault==DELAY) REQUIRE(sim.delayed==1999);
    REQUIRE(sim.timeouts==(fault==STALE || fault==QUERY_ERROR || fault==BLANK_TIMEOUT));
    /* D detach GPU, B submit blank, b confirm, U unregister, C close,
     * M unmap, R release direct memory, G close GPU. */
    switch (fault) {
    case STALE: case QUERY_ERROR: case GPU_TIMEOUT: case PRODUCER_TIMEOUT: case JOIN_FAILURE:
        REQUIRE(sim.retained && !sim.trace[0] && sim.displayed>=0);
        if (fault==STALE || fault==QUERY_ERROR) REQUIRE(sim.tag && sim.polls==2000);
        break;
    case BLANK_TIMEOUT: REQUIRE(!strcmp(sim.trace,"DBG") && sim.tag); break;
    case UNREGISTER_ERROR: REQUIRE(!strcmp(sim.trace,"DBbUG")); break;
    case CLOSE_ERROR: REQUIRE(!strcmp(sim.trace,"DBbUCG")); break;
    case UNMAP_ERROR: REQUIRE(!strcmp(sim.trace,"DBbUCMG")); break;
    default:
        REQUIRE(!strcmp(sim.trace,"DBbUCMRG"));
        REQUIRE(sim.confirmed==(ok?1206u:1u));
    }
}
int main(void)
{
    for (unsigned n=2;n<=4;n++)
        for (int f=0;f<CASES;f++) check(n,(enum fault)f);
    printf("Present Lab: %d simulated application exit cases passed\n",3*CASES);
    return 0;
}
