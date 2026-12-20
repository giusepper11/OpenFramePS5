/* Independent RADV viewer. 4K VideoOut uses 30 by 17 SDR macrotiles. */
#include "camera.h"
#include "render.h"
#include "effects.h"
#include "compare.h"
#include "capture.h"
#include "motion.h"
#include "pace.h"
#include <math.h>
#include <ps5platform/kernel.h>
#include <ps5platform/klog.h>
#include <ps5platform/libc.h>
#include <ps5platform/videoout.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

extern int sceSystemServiceLoadExec(const char *, const char *const []);
extern int sceKernelUsleep(unsigned);
extern uint64_t sceKernelGetProcessTime(void);
extern int sceUserServiceInitialize(const void *);
extern int sceUserServiceGetInitialUser(int *);
extern int scePadInit(void);
extern int scePadOpen(int,int,int,const void *);
extern int scePadReadState(int,void *);
extern int scePadClose(int);

int __wrap_mkstemp(char *path) { return ps5_mkstemps(path,0); }
ssize_t __wrap_readlink(const char *path, char *buffer, size_t size)
{
    (void)path; (void)buffer; (void)size;
    errno = ENOSYS;
    return -1;
}

#ifdef SP_HANGAR
#define SP_PREFIX "[Hangar] "
#else
#define SP_PREFIX "[Sponza] "
#endif
#define LOG(...) do { char line[192]; snprintf(line,sizeof line,SP_PREFIX __VA_ARGS__); \
    sceKernelDebugOutText(0,line); } while (0)

enum { STRIDE=((SP_TILE_WORDS*4+2097151)/2097152)*2097152, BYTES=4*STRIDE };
static int direct;
static uint64_t scan_us;
static int video=-1, allocated, registered;
static int64_t physical;
static void *base;

static int display_open(void)
{
    video = sceVideoOutOpen(0xff,0,0,NULL);
    if (video<0 || sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),
            BYTES,2097152,3,&physical)) return 0;
    allocated=1;
    if (sceKernelMapDirectMemory(&base,BYTES,0x33,0,physical,2097152)) return 0;
    struct ps5_video_out_buffer buffers[4] = {0};
    for (int i=0;i<4;i++) buffers[i].data=(char *)base+i*STRIDE;
    uint64_t attr[10]={0};
    if (sceVideoOutSetFlipRate(video,0)) return 0;
    sceVideoOutSetBufferAttribute2(attr,PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,0,SP_OUT_W,SP_OUT_H,0,0,0);
    int rc=sceVideoOutRegisterBuffers2(video,0,0,buffers,4,attr,0,NULL);
    registered = !rc;
    LOG("VideoOut %dx%d SDR stride=%u register=%x\n",SP_OUT_W,SP_OUT_H,(unsigned)STRIDE,(unsigned)rc);
    return registered;
}

static unsigned pending, pending_hold;
static uint64_t flip_time;
static unsigned measuring, sample_camera, sample_reset;
static uint64_t sample_us;
enum { VIEW_FRAMES=240, TOUR_FRAMES=6*VIEW_FRAMES };
#ifdef SP_PROFILE
enum { PROFILE_WARMUP=30 };
#if defined(SP_COMPACT) || defined(SP_HANGAR_VISUAL)
static unsigned last_slot;
#endif
#ifdef SP_EMBEDDED
#ifdef SP_HANGAR
#define PROFILE_SET "20"
#else
#define PROFILE_SET "21"
#endif
#elif defined(SP_COMPACT_PAIR)
#define PROFILE_SET "19"
#elif defined(SP_COMPACT_GUARD)
#ifdef SP_COMPACT_REPEAT
#define PROFILE_SET "17"
#else
#define PROFILE_SET "16"
#endif
#elif defined(SP_COMPACT_DETAIL)
#define PROFILE_SET "15"
#elif defined(SP_COMPACT_STABLE)
#define PROFILE_SET "12"
#elif defined(SP_HANGAR_VISUAL)
#ifdef SP_COMPACT
#define PROFILE_SET "11"
#else
#define PROFILE_SET "10"
#endif
#elif defined(SP_COMPACT)
#define PROFILE_SET "09"
#elif defined(SP_BUDGET_AUTORUN)
#define PROFILE_SET "06"
#elif defined(SP_FP16)
#define PROFILE_SET "05"
#elif defined(SP_SCRATCH_CONTROL)
#define PROFILE_SET "03"
#else
#define PROFILE_SET "02"
#endif
#ifdef SP_HANGAR
static const char profile_path[]="/data/OpenFrame-Hangar-profile" PROFILE_SET ".tsv";
enum { PROFILE_SECTIONS=4 };
#else
static const char profile_path[]="/data/OpenFrame-Sponza-profile" PROFILE_SET ".tsv";
enum { PROFILE_SECTIONS=6 };
#endif
#include "profile_quality.inc"
static FILE *profile_file;
static uint64_t warmup_flip;
static int retire(sp_compare *stats);

static int profile_open(int gpu)
{
    FILE *prior=fopen(profile_path,"rb");
    if (prior) {
        fclose(prior);
        LOG("profile already exists\n");
        return 0;
    }
    if (errno!=ENOENT || !gpu || !(profile_file=fopen(profile_path,"wb"))) {
        LOG("profile failed to start direct=%d\n",gpu);
        return -1;
    }
    LOG("profile start direct=%d warmup=%u sections=%u\n",gpu,PROFILE_WARMUP,PROFILE_SECTIONS);
    return 1;
}

/* Called after presenting a pair. Its midpoint is confirmed but its real
 * frame is still pending. Use the final warmup midpoint as the time origin
 * for midpoint-to-midpoint intervals, excluding all file operations. */
static int profile_step(sp_effects *effects,sp_compare *stats,unsigned section,
                        unsigned frame,unsigned total)
{
    if (frame==PROFILE_WARMUP) {
        warmup_flip=flip_time;
        sp_profile_reset(effects);
    }
    if (frame!=total) return 1;
    uint64_t elapsed=flip_time-warmup_flip;
    if (!retire(stats)) return 0;
    char line[128];
    int n=snprintf(line,sizeof line,"section\t%u\t%u\t%u\t%llu\n",section,
        total-PROFILE_WARMUP,PROFILE_WARMUP,(unsigned long long)elapsed);
    if (n<=0 || (size_t)n>=sizeof line ||
        fwrite(line,1,(size_t)n,profile_file)!=(size_t)n ||
        !sp_profile_dump(effects,profile_file)) return 0;
    LOG("profile section=%u frames=%u elapsed_us=%llu\n",section,total-PROFILE_WARMUP,
        (unsigned long long)elapsed);
    if (section==PROFILE_SECTIONS) {
#ifdef SP_EMBEDDED
#ifdef SP_HANGAR
        const char *pace_path="/data/OpenFrame-Hangar-pace20.bin";
#else
        const char *pace_path="/data/OpenFrame-Sponza-pace21.bin";
#endif
        if (!sp_pace_write(pace_path)) return 0;
#endif
        n=snprintf(line,sizeof line,"complete\t%u\n",section);
        if (n<=0 || (size_t)n>=sizeof line ||
            fwrite(line,1,(size_t)n,profile_file)!=(size_t)n) return 0;
        int rc=fclose(profile_file);
        profile_file=NULL;
        if (rc) return 0;
        LOG("profile measured sections=%u\n",section);
    }
    return 1;
}
#elif defined(SP_HANGAR)
static const char trace_path[]="/data/OpenFrame-Hangar-001.osp";
#else
static const char trace_path[]="/data/OpenFrame-Sponza-819.osp";
#endif

static int wait_flip(unsigned tag)
{
    uint64_t status[16]={0};
    for (unsigned i=0;i<2000;i++) {
        if (!sceVideoOutGetFlipStatus(video,status) && status[3]==tag) {
            uint64_t observed=sceKernelGetProcessTime();
            if (measuring) sp_pace_confirm(status,observed);
            /* Process time was cross-checked against the flip TSC in build 9. */
            flip_time=status[1] && status[1]<=observed && observed-status[1]<50000
                ? status[1] : observed;
            return 1;
        }
        sceKernelUsleep(500);
    }
    return 0;
}

static int retire(sp_compare *stats)
{
    if (!pending) return 1;
    if (!wait_flip(pending)) return 0;
    pending=0;
    if (stats && !pending_hold) sp_confirm(stats,flip_time,0);
    pending_hold=0;
    return 1;
}

static void display_close(void)
{
    if (video<0) return;
    if (registered && (!retire(NULL) || sceVideoOutSubmitFlip(video,-1,1,0x7fffffff) ||
                       !wait_flip(0x7fffffff) || sceVideoOutUnregisterBuffers(video,0))) return;
    if (sceVideoOutClose(video)) return;
    if (base && sceKernelMunmap(base,BYTES)) return;
    if (allocated) sceKernelReleaseDirectMemory(physical,BYTES);
}

static int present(const uint32_t *src, unsigned frame, sp_compare *stats, int demo,
                   int kind, int defer)
{
    unsigned index=frame%4;
    uint32_t *dst=(uint32_t *)((char *)base+index*STRIDE);
    uint64_t begin=sceKernelGetProcessTime();
    if (!direct) sp_scanout(dst,src,stats,demo);
    uint64_t now=sceKernelGetProcessTime();
    scan_us+=now-begin;
    if (kind==SP_MID && stats->capped) sp_pace_midpoint(now,flip_time);
    uint64_t submit_us=measuring?sceKernelGetProcessTime():0;
    if (pending || sceVideoOutSubmitFlip(video,(int)index,1,frame)) return 0;
#if defined(SP_COMPACT) || defined(SP_HANGAR_VISUAL)
    last_slot=index;
#endif
    if (measuring) sp_pace_submit(frame,stats->mode,sample_camera,kind,
                                  sample_reset,sample_us,submit_us);
    if (defer) {
        pending=frame;
        pending_hold=kind==SP_HOLD;
        return 1;
    }
    if (!wait_flip(frame)) return 0;
    sp_confirm(stats,flip_time,kind==SP_MID);
    return 1;
}

#ifndef SP_HANGAR
#ifndef SP_PROFILE
/* Read the final confirmed slot only after the timing trace has drained. */
static int save_hud(unsigned frame)
{
    const char *path="/data/OpenFrame-Sponza-819-hud.bgra";
    FILE *f=fopen(path,"rb");
    if (f) { fclose(f); return 2; }
    const uint32_t *slot=(const uint32_t *)((char *)base+(frame%4)*STRIDE);
    static uint32_t crop[208][832];
    for (unsigned y=0;y<208;y++) for (unsigned x=0;x<832;x++)
        crop[y][x]=slot[sp_tile_index(x,y)];
    f=fopen(path,"wb");
    if (!f) return 0;
    int ok=fwrite(crop,1,sizeof crop,f)==sizeof crop;
    return !fclose(f) && ok;
}
#endif

/* Probe both slots before the first flip, outside the timed tour. Compare
 * linear readback after the hardware sRGB blit with the tiled compute path. */
static int probe_display(sp_renderer *r, sp_effects *e, float poses[6][8])
{
#ifdef SP_COMPACT
    (void)poses;
    return sp_import_supported(r) && sp_import_display(e,base) && sp_resize(r,SP_W,SP_H)?1:-1;
#else
    if (!sp_import_supported(r) || !sp_import_display(e,base)) return 0;
    const char *error=NULL;
    const uint32_t *real=NULL,*mid=NULL;
    sp_camera c={0};
    float vp[16],previous[16];
    sp_pose(&c,poses,2);
    sp_matrix(&c,previous);
    sp_compare stats={.mode=SP_UP|SP_FG,.capped=1,.sharpness=2};
    struct radv_hud hud;
    sp_hud_data(&stats,&hud,0);
    sp_output(e,1,0,0,1,&hud);
    int ok=sp_resize(r,SP_W,SP_H);
    for (int i=0;i<2 && ok;i++) {
        float jitter[2];
        sp_inputs inputs;
        sp_jitter(i,jitter);
        c.yaw+=i*.01f;
        sp_matrix(&c,vp);
        sp_objects(r,1,2,i/30.f,0);
        ok=sp_draw_gpu(r,vp,previous,jitter[0],jitter[1],&inputs,&error) &&
           sp_effects_run_ex(e,&inputs,1,1,!i,0,2,jitter,1.f/30,tanf(c.fov*.5f),&real,&mid,&error);
    }
    sp_output(e,0,0,0,0,NULL);
    sp_objects(r,0,0,0,0);
    if (!ok || !real || !mid) {
        LOG("scanout probe failed %s\n",error?error:"missing pair");
        return -1;
    }
    static uint32_t reference[SP_OUT_W*SP_OUT_H];
    memcpy(reference,mid,sizeof reference);
    sp_hud(&stats,reference,0);
    unsigned a=sp_scanout_errors(base,reference);
    memcpy(reference,real,sizeof reference);
    sp_hud(&stats,reference,0);
    unsigned b=sp_scanout_errors((const uint32_t *)((char *)base+STRIDE),reference);
    LOG("scanout probe mismatches mid=%u real=%u\n",a,b);
    return !a && !b;
#endif
}

#endif
static int controller(void)
{
    int user;
    sceUserServiceInitialize(NULL);
    if (sceUserServiceGetInitialUser(&user) || scePadInit()<0) return -1;
    return scePadOpen(user,0,0,NULL);
}

#ifdef SP_BUDGET
#include "budget.inc"
#else
#define budget_open() 1
#define budget_trials(device) 1
#define budget_record(stage,e,t) ((void)0)
#define budget_frame(e) ((void)0)
#define budget_close() ((void)0)
#endif

#ifdef SP_HANGAR
#include "../hangar/viewer.inc"
#else
int main(void)
{
#ifdef SP_COMPACT
#ifdef SP_EMBEDDED
    LOG("build=21 embedded FG UHD\n");
#elif defined(SP_COMPACT_PAIR)
    LOG("build=19 FG Compact SDK 1080p to UHD\n");
#else
    LOG("build=18 FG Compact 1080p to UHD\n");
#endif
#else
    LOG("build=17 revision=1 FSR 3.1.6 render=%dx%d display=%dx%d paced=1\n",SP_W,SP_H,SP_OUT_W,SP_OUT_H);
#endif
    sp_scene scene={0};
    sp_renderer *r=NULL;
    sp_effects *effects=NULL;
    int pad=-1;
    const char *error=NULL;
    if (!budget_open()) goto done;
    if (!sp_load(&scene,"/app0/scene.bin")) { LOG("scene load failed\n"); goto done; }
    LOG("vertices=%u triangles=%u\n",scene.vertex_count,scene.index_count/3);
    float poses[6][8];
    memcpy(poses,scene.cameras,sizeof poses);
#ifdef SP_EMBEDDED
    /* Borrowed views must match the processing extent, not just the viewport. */
    r=sp_create(&scene,SP_W,SP_H,&error);
#else
    r=sp_create(&scene,SP_OUT_W,SP_OUT_H,&error);
#endif
    sp_free(&scene);
    if (!r) { LOG("renderer failed %s\n",error); goto done; }
    LOG("rotors=2 glass=%d\n",sp_glass(r));
    if (!display_open()) { LOG("VideoOut failed\n"); goto done; }
    pad=controller();
    of_fsr_radv_device device;
    LOG("creating effects pad=%x\n",(unsigned)pad);
    if (sp_device(r,&device)) {
        if (!budget_trials(&device)) goto done;
        effects=sp_effects_create(&device,&error);
        budget_record(effects?"reference":"reference-failed",effects,NULL);
    }
    if (!effects) LOG("effects unavailable %s\n",error ? error : "device");
    else LOG("effectPeakBytes=%llu\n",(unsigned long long)sp_effects_peak(effects));
    int gpu=effects?probe_display(r,effects,poses):0;
    if (gpu<0) goto done;
    LOG("import=%d direct=%d masks=%d layers=%d\n",sp_import_supported(r),gpu,!!effects,!!effects);
    sp_compare stats={.capped=1,.failed=!effects,.sharpness=2};
    sp_capture capture={0};
    int restart=0;
    unsigned demo=effects ? 1 : 0, phase=0, shown=0;
    float previous[16]={0};
    sp_camera camera={.tour=1};
    sp_pose(&camera,poses,2);
#ifdef SP_PROFILE
    int run=profile_open(gpu);
    if (run<0) goto done;
    measuring=(unsigned)run;
    sp_pace_clear();
    demo=0;
#ifdef SP_COMPACT
    stats.mode=SP_FG;
#else
    stats.mode=SP_UP|SP_FG;
#endif
    unsigned view=0;
#else
    FILE *prior=fopen(trace_path,"rb");
    if (prior) fclose(prior);
    else if (effects) {
        for (unsigned set=811;set<=816;set++) {
            LOG("motion set=%u sim=31/30,63/60,32/30\n",set);
            int result=sp_motion_run(r,effects,poses,set,&error);
            LOG("motion set=%u result=%d\n",set,result);
            if (!result) { LOG("motion failed %s\n",error?error:"unknown"); goto done; }
            if (result<0) { LOG("motion write failed\n"); break; }
        }
        sp_pace_clear();
        measuring=1;
        demo=0;
        LOG("pace start direct=%d gpu_hud=%d tsc_hz=%llu\n",gpu,gpu,(unsigned long long)sceKernelGetTscFrequency());
    }
    unsigned view=measuring?0:sp_next_view(&capture,&stats,0);
    if (view) sp_pose(&camera,poses,view-1);
#endif
    uint64_t last=sceKernelGetProcessTime(), last_flip=0, stage=last;
    uint64_t raster=0, effects_time=0, present_time=0, gpu_up=0, gpu_fg=0, gpu_read=0;
    unsigned count=0, queries=0;
    unsigned holds=0;
    float object_time=0;
    for (unsigned frame=1;shown<0x7ffffffd;frame++) {
        /* Wait before reading the pad, never after sampling it. */
        sp_pace_direct(direct);
        unsigned wait=sp_sample_wait(sceKernelGetProcessTime(),flip_time,stats.capped,
            pending && !pending_hold,pending_hold,stats.mode==(SP_NATIVE|SP_UP));
        if (wait) sceKernelUsleep(wait);
        uint64_t now=sceKernelGetProcessTime();
        sp_input input={0,128,128,128,128,0,0};
        uint64_t report[64]={0};
        if (pad>=0 && !scePadReadState(pad,report) && (report[0]>>32))
            memcpy(&input,report,sizeof input);
        if (input.buttons&0x2000) break;
        if (measuring) input=(sp_input){0,128,128,128,128,0,0};
#ifdef SP_COMPACT
        input.buttons&=~0x8052u;
#endif
        int request=(input.buttons & ~stats.held & 2)!=0;
        int reset=restart || frame==1;
        restart=0;
        if (request && sp_begin(&capture,&stats,0)) reset=1;
        if (capture.set && !capture.slot && !capture.sample)
            LOG("capture set=%u cam=%u\n",capture.set,camera.pose+1);
        if (capture.set) stats.held=input.buttons;
        else reset |= sp_buttons(&stats,input.buttons);
        if ((input.buttons&0xfcfe) || !camera.tour) demo=0;
        /* One short comparison on launch. Any user input takes priority. */
        if (!capture.set && demo && now-stage>=4000000) {
            const unsigned modes[]={0,SP_UP,SP_UP|SP_FG,SP_FG,SP_NATIVE,SP_NATIVE|SP_UP};
            if (demo<sizeof modes/sizeof modes[0]) {
                stats.mode=modes[demo++];
                if (stats.mode&SP_NATIVE) stats.saved=SP_UP|SP_FG;
                sp_pose(&camera,poses,2);
                reset=1;
                stage=now;
            } else {
                demo=0;
                stats.mode=SP_UP|SP_FG;
                reset=1;
            }
        }
        unsigned pose=camera.pose;
        int touring=camera.tour;
        float dt=now>last ? (float)(now-last)*1e-6f : 1.f/30;
        if (measuring) {
            unsigned index=(frame-1)%TOUR_FRAMES;
#ifndef SP_PROFILE
            stats.mode=frame<=TOUR_FRAMES ? SP_UP : SP_UP|SP_FG;
#endif
            reset=index%VIEW_FRAMES==0;
            if (reset) sp_pose(&camera,poses,index/VIEW_FRAMES);
            dt=1.f/30;
            sample_camera=camera.pose+1;
            sample_reset=reset;
            sample_us=sceKernelGetProcessTime();
        } else if (capture.set) dt=1.f/30;
        else if (dt>.25f) reset=1;
        camera.locked=(int)stats.locked;
        sp_step(&camera,poses,input,reset ? 0 : dt);
        if (!camera.tour) demo=0;
        if (reset && (!measuring || (frame-1)%TOUR_FRAMES==0)) {
            if (!retire(&stats)) { LOG("reset flip failed\n"); break; }
            stats.since=0;
        }
        reset |= pose!=camera.pose || touring!=camera.tour;
        last=now;
        float vp[16], jitter[2]={0};
        int native=!!(stats.mode&SP_NATIVE);
        if (reset) {
            phase=0;
            if (!sp_resize(r,native?SP_OUT_W:SP_W,native?SP_OUT_H:SP_H)) {
                LOG("viewport failed\n");
                break;
            }
        }
#ifdef SP_COMPACT_STABLE
        if (stats.mode&SP_FG) sp_compact_jitter(phase++,jitter);
#endif
        if (stats.mode&SP_UP) sp_jitter(phase++%(native?8:32),jitter);
        sp_matrix(&camera,vp);
        float prior_time=object_time;
        if (measuring) object_time=((frame-1)%VIEW_FRAMES)/30.f;
        else if (!capture.set && !camera.locked) object_time+=dt;
        sp_objects(r,1,camera.pose,object_time,reset?object_time:prior_time);
        sp_inputs inputs;
        uint64_t start=sceKernelGetProcessTime();
        const uint32_t *real=NULL, *mid=NULL;
        if (effects ? !sp_draw_gpu(r,vp,reset?vp:previous,jitter[0],jitter[1],&inputs,&error)
                    : !(real=sp_draw(r,vp,&error))) {
            LOG("draw failed %s\n",error); break;
        }
        uint64_t drawn=sceKernelGetProcessTime();
        memcpy(previous,vp,sizeof vp);
        int fg=(stats.mode&SP_FG)!=0;
        int hold=stats.capped && !fg && !capture.set;
        direct=gpu && effects && !capture.set;
        struct radv_hud hud;
        if (direct) sp_hud_data(&stats,&hud,demo);
        if (effects) sp_output(effects,direct,shown+1,hold,0,direct?&hud:NULL);
        if (effects && !sp_effects_run_ex(effects,&inputs,stats.mode&SP_UP,stats.mode&SP_FG,
            reset,native,stats.sharpness,jitter,reset?1.f/30:dt,tanf(camera.fov*.5f),&real,&mid,&error)) {
#ifdef SP_COMPACT
            budget_record(error?error:"effects-failed",effects,NULL);
#endif
            LOG("effects failed %s\n",error ? error : "unknown");
            if (measuring) break;
            sp_effects_destroy(effects);
            effects=NULL;
            direct=0;
            hold=stats.capped && !capture.set;
            fg=0;
            stats.failed=1;
            stats.since=demo=0;
            stats.mode=native?SP_NATIVE:0;
            if (!(real=sp_draw(r,vp,&error))) { LOG("fallback failed\n"); break; }
            mid=NULL;
        }
        budget_frame(effects);
        uint64_t processed=sceKernelGetProcessTime();
        /* At most one real flip in flight, in a separate VideoOut buffer.
         * Render the next pair while it scans out. Confirm its tag before
         * submitting anything else, including at cuts and on shutdown. */
        unsigned samples=stats.samples;
        if (!retire(&stats)) { LOG("pending flip failed\n"); break; }
        int window=stats.samples!=samples;
        /* A cut has no midpoint. Keep its real flip asynchronous too, so
         * the first subsequent pair still has two refreshes to finish. */
        sp_compare overlay=stats;
        if (mid && !present(mid,++shown,&stats,demo,SP_MID,0)) { LOG("mid flip failed\n"); break; }
        if (!present(real,++shown,&stats,demo,SP_REAL,fg)) { LOG("real flip failed\n"); break; }
        if (hold) {
            /* Repeat the exact pixels in the next buffer. This refresh is
             * traced but contributes neither a real nor a generated frame. */
            if (!present(real,++shown,&overlay,demo,SP_HOLD,1)) { LOG("hold failed\n"); break; }
            ++holds;
        }
        window |= stats.samples>samples;
        last_flip=sceKernelGetProcessTime();
#ifdef SP_PROFILE
        if (measuring) {
            unsigned within=(frame-1)%VIEW_FRAMES+1;
            if ((!mid && within>1) ||
                !profile_step(effects,&stats,sample_camera,within,VIEW_FRAMES)) {
                LOG("profile failed frame=%u\n",frame);
                break;
            }
            if (frame==TOUR_FRAMES) {
                measuring=0;
                int exact=verify_pairs(r,effects,poses);
                LOG("profile complete sections=%u exact=%d/%u\n",PROFILE_SECTIONS,exact,2*PROFILE_SECTIONS);
#ifdef SP_BUDGET_AUTORUN
                budget_record(exact<0?"replay-failed":"completed",effects,NULL);
                break;
#endif
                if (exact<0) break;
                sp_pose(&camera,poses,2);
                restart=1;
                continue;
            }
        }
#else
        if (measuring && frame==2*TOUR_FRAMES) {
            if (!retire(&stats)) { LOG("drain failed\n"); break; }
            measuring=0;
            LOG("hud capture direct=%d result=%d\n",direct,save_hud(shown));
            unsigned saved=sp_pace_write(trace_path);
            LOG("pace saved=%u expected=%u tsc_hz=%llu\n",saved,4*TOUR_FRAMES-6,
                (unsigned long long)sceKernelGetTscFrequency());
            sp_pose(&camera,poses,2);
            restart=1;
            continue;
        }
#endif
        if (capture.set) {
            int status=sp_collect(&capture,&stats,real);
            restart=status!=0;
            if (status<0 || status==2) {
                LOG("capture set=%u files=%u %s\n",capture.set,capture.slot,
                    status==2?"complete":"failed");
                stats.notice=status==2?1:2;
                stats.notice_frames=90;
                sp_finish(&capture,&stats);
                if (view) {
                    view=status==2 ? sp_next_view(&capture,&stats,view) : 0;
                    sp_pose(&camera,poses,view?view-1:2);
                }
                stage=sceKernelGetProcessTime();
            }
            continue;
        }
        /* Per real frame, including both presentations if FG ran. Discard
         * reset work and file I/O. Query durations are nested in effects. */
        if (!stats.samples && !stats.shown) {
            count=queries=0;
            raster=effects_time=present_time=gpu_up=gpu_fg=gpu_read=scan_us=0;
        } else {
            ++count;
            raster+=drawn-start;
            effects_time+=processed-drawn;
            present_time+=last_flip-processed;
            unsigned up,fg,read_us;
            if (effects && sp_effects_us(effects,&up,&fg,&read_us)) {
                ++queries;
                gpu_up+=up;
                gpu_fg+=fg;
                gpu_read+=read_us;
            }
            if (window) {
                unsigned q=queries ? queries : 1;
                LOG("us mode=%u n=%u draw=%u effects=%u present=%u tile=%u q=%u up=%u fg=%u read=%u\n",
                    stats.mode,count,(unsigned)(raster/count),(unsigned)(effects_time/count),
                    (unsigned)(present_time/count),(unsigned)(scan_us/count),queries,
                    (unsigned)(gpu_up/q),(unsigned)(gpu_fg/q),(unsigned)(gpu_read/q));
                count=queries=0;
                raster=effects_time=present_time=gpu_up=gpu_fg=gpu_read=scan_us=0;
            }
        }
        if (stats.notice_frames) stats.notice_frames--;
        if (reset && effects)
            LOG("peak=%llu RCAS=%u\n",(unsigned long long)sp_effects_peak(effects),
                stats.mode&SP_UP ? 25*stats.sharpness : 0);
        if (reset || window)
            LOG("mode=%u cap=%u real=%u shown=%u fps10=%u/%u cam=%u reset=%d mid=%d locked=%u center=%08x\n",
                stats.mode,stats.capped,frame-(pending && !pending_hold),shown-holds-(pending && !pending_hold),
                stats.real10,stats.shown10,camera.pose+1,reset,
                mid!=NULL,stats.locked,direct?0:real[stats.failed && !native ? SP_W*SP_H/2+SP_W/2 : SP_OUT_W*SP_OUT_H/2+SP_OUT_W/2]);
    }
done:
#ifdef SP_PROFILE
    if (profile_file) fclose(profile_file);
#endif
    if (pad>=0) scePadClose(pad);
    budget_record("before-release",effects,NULL);
    if (effects) sp_effects_destroy(effects);
    display_close();
    if (r) sp_destroy(r);
    budget_close();
    LOG("requesting shell exit\n");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
#endif
