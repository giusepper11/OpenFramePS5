/* Local synthetic VideoOut adapter. Never linked into the portable SDK. */
#include "fsr31_internal.h"
#include <ps5platform/kernel.h>
#include <ps5platform/klog.h>
#include <ps5platform/videoout.h>
#include <stdio.h>
#include <string.h>

extern int sceKernelUsleep(unsigned);
extern uint64_t sceKernelGetProcessTime(void);

enum { STRIDE = 16*1024*1024, BYTES = 3*STRIDE, SIDE = 128, WORDS = SIDE*SIDE*4 };
struct flip {
    unsigned tag, index;
    uint64_t target;
    of_fsr_kind kind;
};
static struct {
    of_fsr_context *ctx;
    int handle, allocated, registered, failed, active, inject, armed;
    int64_t physical;
    void *base;
    struct flip slots[2];
    unsigned head, count, peak, queued, shown, misses, fallback, overlaps, held, hud, reset;
    uint64_t target;
    float real[WORDS], generated[WORDS], original[WORDS];
    unsigned char ids[6];
} v = {.handle = -1};

#define LOG(...) do { char msg[224]; snprintf(msg, sizeof msg, "[OpenFrame] video " __VA_ARGS__); \
    sceKernelDebugOutText(0, msg); } while (0)
#define REQUIRE(x) do { if (!(x)) { LOG("failed line=%d\n", __LINE__); v.failed=1; return; } } while (0)

static uint64_t now(void *user)
{
    (void)user;
    return sceKernelGetProcessTime();
}

/* SW_64KB_R_X, 15 macrotiles across. Bits below the tile index are in pixels. */
static unsigned address(unsigned x, unsigned y)
{
    unsigned block = (y/128)*15 + x/128;
    return (block<<14) ^ (x&3) ^ ((y&7)<<2) ^ ((x&28)<<3) ^
           (((y&120)<<3) ^ ((x&32)<<4) ^ ((x&64)<<2)) ^
           ((y&8)<<7) ^ ((x&80)<<7) ^ ((y&64)<<6);
}

static unsigned channel(float f)
{
    return f > 0 ? (f < 1 ? (unsigned)(255*f+.5f) : 255) : 0;
}

static uint64_t compose(void *user, const of_fsr_slot *s)
{
    (void)user;
    if (v.count >= 2 || s->overlay != v.ids+5 || v.queued >= 10) return 0;
    unsigned tag = ++v.queued, index = tag%3;
    uint32_t *out = (uint32_t *)((char *)v.base + index*STRIDE);
    const float *scene = s->kind == OF_ORIGINAL ? v.original : s->scene;
    const unsigned ink = 0xff00e9c2;
    for (unsigned y=0; y<1080; ++y) for (unsigned x=0; x<1920; ++x) {
        unsigned color = 0xff101824;
        if (x>=448 && x<1472 && y>=28 && y<1052) {
            const float *p = scene + 4*((y-28)/8*SIDE + (x-448)/8);
            color = 0xff000000 | channel(p[0])<<16 | channel(p[1])<<8 | channel(p[2]);
        }
        if (x>=480 && x<672 && y>=60 && y<84) color = ink;
        out[address(x,y)] = color;
    }
    for (unsigned i=0; i<15*9*16384; i+=16)
        __asm__ volatile("clflush (%0)" : : "r"(out+i) : "memory");
    __asm__ volatile("mfence" ::: "memory");
    v.slots[v.count++] = (struct flip){tag,index,s->target_us,s->kind};
    if (v.count > v.peak) v.peak = v.count;
    return tag;
}

static of_fsr_status retire(void *user, uint64_t ticket)
{
    (void)user;
    if (!v.armed || v.head >= v.count || ticket != v.slots[v.head].tag) return OF_PENDING;
    uint64_t status[16] = {0};
    if (sceVideoOutGetFlipStatus(v.handle,status) || status[3] != ticket) return OF_PENDING;
    struct flip f = v.slots[v.head++];
    v.armed = 0;
    /* Verify the shown surface, including a clear border around the HUD. */
    volatile uint32_t *out = (uint32_t *)((char *)v.base + f.index*STRIDE);
    unsigned hits = 0;
    for (unsigned y=59; y<=84; ++y) for (unsigned x=479; x<=672; ++x) {
        int inside = x>=480 && x<672 && y>=60 && y<84;
        if ((out[address(x,y)] == 0xff00e9c2) != inside) v.failed = 1;
        hits += out[address(x,y)] == 0xff00e9c2;
    }
    v.hud += hits == 4608;
    ++v.shown;
    LOG("shown=%u kind=%c buffer=%u hud=%u delayUs=%u\n", f.tag, "GRO"[f.kind],
        f.index,hits,(unsigned)(now(NULL)-f.target));
    return OF_FSR_OK;
}

static of_fsr_status ready(void *user, void *fence, uint64_t id)
{
    (void)user;
    return fence == v.ids+4 && id == v.shown+1 ? OF_FSR_OK : OF_BAD_SYNC;
}

/* Inputs are snapshots copied only after RADV fence completion and invalidation. */
static of_fsr_status record(void *user, const of_fsr_frame *f, const of_dispatch *d, uint64_t *ticket)
{
    (void)user;
    if (f->overlay.handle || d->reset != (f->id==1 || f->id==4 || f->id==5 || f->id==8))
        v.failed = 1;
    v.reset += d->reset;
    *ticket = f->id;
    return OF_FSR_OK;
}

static of_fsr_status complete(void *user, uint64_t ticket)
{
    (void)user;
    return ticket && !v.inject ? OF_FSR_OK : OF_FAILED;
}

static void release(void *user) { (void)user; }

void video_start(void)
{
    unsigned char used[2048] = {0};
    for (unsigned i=0; i<16384; ++i) {
        unsigned p = address(i%128,i/128);
        REQUIRE(p<16384 && !(used[p/8] & (1u<<(p%8))));
        used[p/8] |= 1u<<(p%8);
    }
    v.handle = sceVideoOutOpen(0xff,0,0,NULL);
    LOG("open=%x\n", (unsigned)v.handle);
    REQUIRE(v.handle >= 0);
    REQUIRE(!sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),BYTES,2097152,3,&v.physical));
    v.allocated = 1;
    REQUIRE(!sceKernelMapDirectMemory(&v.base,BYTES,0x33,0,v.physical,2097152));
    struct ps5_video_out_buffer buffers[3] = {0};
    for (unsigned i=0;i<3;++i) buffers[i].data = (char *)v.base+i*STRIDE;
    uint64_t attr[10] = {0};
    REQUIRE(!sceVideoOutSetFlipRate(v.handle,0));
    sceVideoOutSetBufferAttribute2(attr,PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,0,1920,1080,0,0,0);
    REQUIRE(!sceVideoOutRegisterBuffers2(v.handle,0,0,buffers,3,attr,0,NULL));
    v.registered = 1;
    of_backend backend = {&v,OF_FSR_MODE_BIT(OF_FG)|OF_FSR_MODE_BIT(OF_COMBINED),ready,record,complete,release,NULL};
    of_fsr_config config = {OF_FSR_VERSION,sizeof config,1,&v,&v,&v};
    REQUIRE(of_create_backend(&config,&backend,&v.ctx)==OF_FSR_OK);
}

static void arm(void)
{
    struct flip f = v.slots[v.head];
    while (now(NULL)<f.target) sceKernelUsleep(250);
    int result = sceVideoOutSubmitFlip(v.handle,f.index,1,f.tag);
    if (result) LOG("submit=%x\n",(unsigned)result);
    REQUIRE(!result);
    v.armed = 1;
}

static void wait_flip(void)
{
    uint64_t end = now(NULL)+500000;
    of_fsr_status result;
    do {
        sceKernelUsleep(500);
        result = of_fsr_poll(v.ctx);
    } while (v.armed && now(NULL)<end);
    REQUIRE(!v.armed);
    if (v.head == v.count) {
        REQUIRE(result == (v.inject ? OF_FAILED : OF_FSR_OK));
        of_fsr_report r = {.version=OF_FSR_VERSION,.size=sizeof r};
        REQUIRE(of_fsr_get_report(v.ctx,&r)==OF_FSR_OK && r.real==OF_PRESENTED);
        REQUIRE(r.generated == (r.id==3 ? OF_MISSED : r.id==7 ? OF_DISCARDED :
                (r.id==2 || r.id==6) ? OF_PRESENTED : OF_NO_SLOT));
        REQUIRE(r.fallback == (v.inject ? OF_EFFECT_FAILED : OF_NO_FALLBACK));
        v.misses += r.generated==OF_MISSED;
        v.fallback += r.fallback!=OF_NO_FALLBACK;
        LOG("id=%u generated=%d fallback=%d depth=%u\n",(unsigned)r.id,r.generated,r.fallback,v.count);
        v.active = 0;
    } else REQUIRE(result==OF_PENDING);
}

void video_before_submit(void)
{
    if (v.active && !v.failed) arm();
}

int video_pending(void)
{
    return v.armed && !v.failed && sceVideoOutIsFlipPending(v.handle)>0;
}

void video_drain(int concurrent)
{
    if (!v.active || v.failed) return;
    v.overlaps += concurrent;
    wait_flip();
}

void video_original(const float *input)
{
    for (unsigned y=0; y<SIDE; ++y) for (unsigned x=0; x<SIDE; ++x)
        memcpy(v.original+4*(y*SIDE+x),input+4*(y/2*64+x/2),16);
}

void video_frame(unsigned mode, unsigned frame, const float *real, const float *generated)
{
    if (v.failed) return;
    REQUIRE(!v.active);
    unsigned id = 4*mode+frame+1;
    memcpy(v.real,real,sizeof v.real);
    if (generated) memcpy(v.generated,generated,sizeof v.generated);
    of_fsr_extent small = {64,64}, large = {128,128};
    of_fsr_frame f = {.version=OF_FSR_VERSION,.size=sizeof f,.id=id,.view=1,
        .time_us=id*16000,.delta_us=16000,.mode=mode?OF_COMBINED:OF_FG,.render=small,.display=large,
        .ui=OF_OVERLAY,.depth_range=OF_FORWARD,.direction=OF_TO_PREVIOUS,.motion_scale={1,1},
        .near_z=1,.far_z=100,.vertical_fov=1,.meters_per_unit=1,.pre_exposure=1,
        .ready_fence=v.ids+4,.ready_value=v.shown+1,.reset=frame==3};
    f.color = (of_fsr_image){mode?(void *)v.ids:(void *)v.real,1,mode?small:large,
                             OF_RGBA16F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
    f.depth = (of_fsr_image){v.ids+1,1,small,OF_R32F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
    f.motion = f.depth;
    f.motion.handle = v.ids+2;
    f.motion.format = OF_RG16F;
    f.overlay = (of_fsr_image){v.ids+5,1,large,OF_RGBA16F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
    f.real_output = (of_fsr_image){v.real,1,large,OF_RGBA16F,OF_LINEAR,OF_STORAGE,OF_WRITABLE};
    f.generated_output = f.real_output;
    f.generated_output.handle = v.generated;
    v.count = v.head = 0;
    v.inject = id==7;
    v.target = now(NULL)+240000;
    of_fsr_schedule s = {OF_FSR_VERSION,sizeof s,v.target,now,compose,retire};
    if (id==3) sceKernelUsleep(160000);
    REQUIRE(of_fsr_schedule_frame(v.ctx,&f,&s)==OF_FSR_OK);
    v.active = 1;
    REQUIRE(of_fsr_poll(v.ctx)==OF_PENDING && v.count>=1);
    REQUIRE(of_fsr_reset(v.ctx)==OF_PENDING && of_fsr_destroy(&v.ctx)==OF_PENDING);
    ++v.held;
    if (v.count==2) {
        REQUIRE(v.slots[0].kind==OF_GENERATED && generated);
        arm();
        if (v.failed) return;
        wait_flip();
        if (v.failed) return;
    }
    REQUIRE(v.slots[v.head].kind==(v.inject?OF_ORIGINAL:OF_REAL));
    if (frame==3) {
        video_before_submit();
        video_drain(0);
    }
}

#include "adapter.h"

static unsigned game_index = 1; /* Last diagnostic tag is 10. */

static void game_prepare(const uint32_t *pixels)
{
    /* Keep the current scanout intact until its replacement has shown. */
    static int initialized;
    game_index = (game_index+1)%3;
    uint32_t *out = (uint32_t *)((char *)v.base + game_index*STRIDE);
    if (initialized<3) {
        memset(out,0,STRIDE);
        ++initialized;
    }
    for (unsigned y=0;y<1024;++y) for (unsigned x=0;x<1024;++x)
        out[address(448+x,28+y)] = pixels[(y/8)*128+x/8];
    for (unsigned i=0; i<15*9*16384; i+=16)
        __asm__ volatile("clflush (%0)" : : "r"(out+i) : "memory");
    __asm__ volatile("mfence" ::: "memory");
}

static int game_show(unsigned tag)
{
    return !sceVideoOutSubmitFlip(v.handle,game_index,1,tag);
}

static int game_shown(unsigned tag)
{
    uint64_t status[16] = {0};
    return !sceVideoOutGetFlipStatus(v.handle,status) && status[3]==tag;
}

static void game_sleep(unsigned us) { sceKernelUsleep(us); }
static void game_log(const char *line) { sceKernelDebugOutText(0,line); }

int video_game(const of_fsr_radv_device *device)
{
    if (v.failed || v.active || v.shown!=10) return 0;
    of_fsr_radv_session *session = NULL;
    if (of_fsr_radv_open(device,&session)!=OF_FSR_OK) return 0;
    const drift_platform platform = {sceKernelGetProcessTime,game_sleep,game_prepare,game_show,game_shown,game_log};
    int ok = 1;
    for (int mode=OF_BYPASS; mode<=OF_COMBINED; ++mode) {
        LOG("Drift Gate v1 mode=%d starting\n",mode);
        if (!drift_run(session,&platform,(of_fsr_mode)mode)) { ok = 0; break; }
    }
    return of_fsr_radv_close(&session)==OF_FSR_OK && ok;
}

int video_finish(void)
{
    int ok = !v.failed && v.ctx && of_fsr_destroy(&v.ctx)==OF_FSR_OK;
    if (v.handle>=0) {
        for (unsigned i=0;i<100 && sceVideoOutIsFlipPending(v.handle)>0;++i) sceKernelUsleep(1000);
        /* Detach the last scanout before releasing the registered set. */
        if (v.registered) {
            int blank = sceVideoOutSubmitFlip(v.handle,-1,1,100);
            uint64_t status[16] = {0};
            for (unsigned i=0; !blank && i<200; ++i) {
                sceKernelUsleep(1000);
                if (!sceVideoOutGetFlipStatus(v.handle,status) && status[3]==100) break;
            }
            LOG("blank=%x last=%u\n",(unsigned)blank,(unsigned)status[3]);
            if (blank || status[3]!=100) ok = 0;
        }
        int unregister = v.registered ? sceVideoOutUnregisterBuffers(v.handle,0) : 0;
        int close = sceVideoOutClose(v.handle);
        LOG("unregister=%x close=%x\n",(unsigned)unregister,(unsigned)close);
        if (close || unregister) ok = 0;
        if (!close) {
            int unmap = v.base ? sceKernelMunmap(v.base,BYTES) : 0;
            int freed = !unmap && v.allocated ? sceKernelReleaseDirectMemory(v.physical,BYTES) : 0;
            LOG("unmap=%x release=%x\n",(unsigned)unmap,(unsigned)freed);
            if (unmap || freed) ok = 0;
        }
    }
    ok = ok && v.shown==10 && v.hud==10 && v.misses==1 && v.fallback==1 &&
         v.overlaps && v.peak==2 && v.held==8 && v.reset==4;
    LOG("result=%s shown=%u hud=%u misses=%u fallback=%u overlap=%u peak=%u held=%u resets=%u\n",
        ok?"PASS":"FAIL",v.shown,v.hud,v.misses,v.fallback,v.overlaps,v.peak,v.held,v.reset);
    return ok;
}
