/* Independent synthetic producer and synchronous GPU presenter. */
#include "producer.h"
#ifdef LAB_BRIDGE
#include "bridge.h"
#endif
#include "gpu.h"
#ifdef LAB_AGC_V2
#include "native_graph/timing.h"
#endif
#if defined(LAB_OGM40) || defined(LAB_LIVE41)
#include "ogm/ogm.h"
#endif
#include "handoff.h"
#ifndef LAB_TEST_PLATFORM
#include <ps5platform/kernel.h>
#include <ps5platform/klog.h>
#include <ps5platform/libc.h>
#include <ps5platform/videoout.h>
#endif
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

#if !defined(LAB_SDR73) && !defined(LAB_TEST_PLATFORM) && (!defined(LAB_HDR64) || defined(LAB_SCENE68))
int __wrap_mkstemp(char *path) { return ps5_mkstemps(path,0); }
ssize_t __wrap_readlink(const char *path, char *buffer, size_t size)
{
    (void)path; (void)buffer; (void)size;
    errno = ENOSYS;
    return -1;
}

#endif

#define LOG(...) do { char line[256]; snprintf(line,sizeof line,"[PresentLab] " __VA_ARGS__); \
    sceKernelDebugOutText(0,line); } while (0)

#ifdef LAB_VIDEO46
#include "video46.h"
extern int sceVideoOutGetOutputStatus(int,void *);
enum { ALIGN=2097152, STRIDE=32*1024*1024, BLANK=0x7fffffff };
static unsigned output_range(int video,const char *stage)
{
    uint64_t raw[24]={0};
    unsigned fields[2];
    int rc=sceVideoOutGetOutputStatus(video,raw);
    memcpy(fields,raw,sizeof fields);
    LOG("status stage=%s rc=%x resolution=%u dynamic_range=%u\n",
        stage,(unsigned)rc,fields[0],fields[1]);
    return rc ? 0 : fields[1];
}
#else
enum { ALIGN=2097152, STRIDE=((LAB_WORDS*4+ALIGN-1)/ALIGN)*ALIGN, BLANK=0x7fffffff };
#endif
typedef struct {
    int video, allocated, mapped, registered;
    int64_t physical;
    void *base;
    unsigned bytes, pending;
    handoff ownership;
    unsigned confirmed[4], retired;
} display;

static int checked(const char *name,int rc)
{
    if (rc) LOG("%s rc=%x\n",name,(unsigned)rc);
    return rc==0;
}

static int open_display(display *d,unsigned count)
{
    if (!handoff_init(&d->ownership,count)) return 0;
    d->bytes=STRIDE*count;
    d->video=sceVideoOutOpen(PS5_VIDEO_OUT_USER_SYSTEM,0,0,NULL);
    if (d->video<0) return checked("open",d->video);
#ifdef LAB_VIDEO46
    if (output_range(d->video,"open")!=2) {
        LOG("SKIP HDR output unavailable or unknown\n");
        return 0;
    }
#endif
    if (!checked("allocate",sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),
            d->bytes,ALIGN,3,&d->physical))) return 0;
    d->allocated=1;
    if (!checked("map",sceKernelMapDirectMemory(&d->base,d->bytes,0x33,0,d->physical,ALIGN))) return 0;
    d->mapped=1;
    struct ps5_video_out_buffer buffers[4]={0};
    for (unsigned i=0;i<count;i++) buffers[i].data=(char *)d->base+i*STRIDE;
    uint64_t attr[10]={0};
    if (!checked("rate",sceVideoOutSetFlipRate(d->video,0))) return 0;
#ifdef LAB_VIDEO46
    sceVideoOutSetBufferAttribute2(attr,VIDEO46_PQ,
        PS5_VIDEO_OUT_TILING_64KB_R_X,3840,2160,0,0,0);
#else
    sceVideoOutSetBufferAttribute2(attr,PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,
        PS5_VIDEO_OUT_TILING_64KB_R_X,LAB_W,LAB_H,0,0,0);
#endif
    d->registered=checked("register",sceVideoOutRegisterBuffers2(d->video,0,0,buffers,count,attr,0,NULL));
    return d->registered;
}

static int flip(display *d,int slot,unsigned tag,uint64_t *shown,unsigned *fallback)
{
    if (d->pending || !checked("submit",sceVideoOutSubmitFlip(d->video,slot,PS5_VIDEO_OUT_FLIP_VSYNC,tag)))
        return 0;
    d->pending=tag;
    uint64_t status[16]={0};
    for (unsigned i=0;i<2000;i++) {
#ifdef LAB_ASYNC69
        if (slot==0) poll69();
#endif
        if (!sceVideoOutGetFlipStatus(d->video,status) && status[3]==tag) {
            uint64_t now=sceKernelGetProcessTime();
            if (shown) {
                if (status[1] && status[1]<=now && now-status[1]<50000) *shown=status[1];
                else { *shown=now; ++*fallback; }
            }
            d->pending=0;
            return 1;
        }
        sceKernelUsleep(500);
    }
    LOG("timeout expected=%u last=%llu\n",tag,(unsigned long long)status[3]);
    return 0;
}

static int close_display(display *d)
{
    /* Never release a mapping while the display might still reference it. */
    if (d->pending) return 0;
    if (d->registered && (!flip(d,-1,BLANK,NULL,NULL) ||
        !checked("unregister",sceVideoOutUnregisterBuffers(d->video,0)))) return 0;
    if (d->video>=0 && !checked("close",sceVideoOutClose(d->video))) return 0;
    if (d->mapped && !checked("unmap",sceKernelMunmap(d->base,d->bytes))) return 0;
    return !d->allocated || checked("release",sceKernelReleaseDirectMemory(d->physical,d->bytes));
}

#ifdef LAB_SCENE76
#include "scene76.inc"
#elif defined(LAB_PROFILE78)
#include "profile78.inc"
#elif defined(LAB_SDR73)
#include "sdr73.inc"
#elif defined(LAB_HDR63)
#include "hdr63.inc"
#elif defined(LAB_VIDEO46)
int main(void)
{
    display d={.video=-1};
    LOG("build=46 VideoOut 3840x2160 PQ token=%llx\n",(unsigned long long)VIDEO46_PQ);
    int ok=open_display(&d,2);
    if (ok) {
        LOG("registered buffers=2 stride=%u\n",STRIDE);
        ok=output_range(d.video,"registered")==2;
    }
    for (unsigned slot=0;ok && slot<2;slot++) {
        uint32_t *p=(uint32_t *)((char *)d.base+slot*STRIDE);
        video46_fill(p,slot);
        for (unsigned i=0;i<VIDEO46_WORDS;i+=16)
            __asm__ volatile("clflushopt %0" : "+m"(p[i]) : : "memory");
        __asm__ volatile("sfence" ::: "memory");
        ok=flip(&d,slot,4601+slot,NULL,NULL);
        if (ok) {
            LOG("shown slot=%u tag=%u\n",slot,4601+slot);
            sceKernelUsleep(8000000);
            ok=output_range(d.video,slot?"second":"first")==2;
        }
    }
    if (!close_display(&d)) ok=0;
    else if (ok) LOG("blank=confirmed released=1\n");
    LOG("%s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
#else
#ifdef LAB_ADAPTIVE11
#include "adaptive.h"
#endif
#ifdef LAB_RECOVERY13
#include "recovery.h"
#endif
#ifdef LAB_API18
#include <openframe/pacing.h>
#elif defined(LAB_INTEGRATED16)
#include "profile.h"
#endif
typedef struct {
    uint32_t interval[LAB_SAMPLES], wait[LAB_SAMPLES], compute[LAB_SAMPLES];
#ifdef LAB_QUALITY15
    lab_quality quality;
#endif
#ifdef LAB_RECOVERY13
    lab_recovery recovery;
    uint64_t last_real;
    unsigned real_late,direct_count;
#elif defined(LAB_LOAD49)
    uint64_t last_real;
    unsigned real_late;
#endif
#ifdef LAB_ADAPTIVE11
    lab_pacer pacer;
    uint32_t delays[LAB_PAIRS];
#endif
    uint32_t source[LAB_PAIRS], age[LAB_PAIRS];
    unsigned counts[3], late, fallback, signature, changed;
#ifdef LAB_NGP
#ifdef LAB_MULTI26
#ifdef LAB_REFERENCE27
    fraction_stats quality27[3];
#endif
    unsigned grid[3],unique;
    uint32_t cost[3][LAB_PAIRS];
#endif
    unsigned distinct,mid_signature;
#ifdef LAB_VISUAL33
    visual33_stats visual;
#endif
    uint32_t mid_time[LAB_PAIRS];
#ifdef LAB_AGC_V2
    uint32_t stages[AGC_STEPS+1][LAB_PAIRS];
    unsigned samples;
#ifdef LAB_AGC_V3
    uint32_t ticks[LAB_PAIRS];
    unsigned valid_ticks,dispatches,barriers,flushes,words;
    uint64_t tick_sum,submit_us;
#endif
#endif
#endif
    uint64_t start, previous;
} metrics;

#ifdef LAB_BENCH9
#include "lab9.inc"
#else
static void summary(metrics *m,const lab_session *s,unsigned n,producer *p)
{
#ifdef LAB_VIEWER
    LOG("n=%u scene=%u mode=%u changed=%u last=%08x\n",s->buffers,s->scene,s->mode,m->changed,m->signature);
#endif
#ifdef LAB_NGP
    LOG("n=%u scene=%u mode=%u distinct=%u mid95=%u mid_sig=%08x\n",
        s->buffers,s->scene,s->mode,m->distinct,lab_percentile(m->mid_time,m->counts[MID],95),m->mid_signature);
#endif
    unsigned p95=lab_percentile(m->interval,n,95);
    unsigned p99=lab_percentile(m->interval,n,99);
    LOG("n=%u scene=%u mode=%u real=%u mid=%u hold=%u elapsed_us=%llu dt95=%u dt99=%u late=%u compute95=%u submit95=%u fallback=%u\n",
        s->buffers,s->scene,s->mode,m->counts[REAL],m->counts[MID],m->counts[HOLD],
        (unsigned long long)(m->previous-m->start),p95,p99,m->late,
        lab_percentile(m->compute,n,95),lab_percentile(m->wait,n,95),m->fallback);
    for (unsigned i=0;i<LAB_PAIRS;i++)
        m->source[i]=(uint32_t)(p->produced[i+1]-p->produced[i]);
#ifdef LAB_SHARED5
    if (p->gated) {
        static uint32_t total[LAB_PAIRS];
        for (unsigned i=0;i<LAB_PAIRS;i++) total[i]=m->age[i]+p->render[i+1];
#ifdef LAB_RENDERER8
        LOG("surface=8 request_to_real50=%u request_to_real95=%u\n",
#elif defined(LAB_GPU7)
        LOG("surface=7 request_to_real50=%u request_to_real95=%u\n",
#else
        LOG("surface=5 request_to_real50=%u request_to_real95=%u\n",
#endif
            lab_percentile(total,n/2,50),lab_percentile(total,n/2,95));
    }
#endif
    unsigned age50=lab_percentile(m->age,LAB_PAIRS,50);
    unsigned age95=lab_percentile(m->age,LAB_PAIRS,95);
    LOG("n=%u scene=%u mode=%u source_us=%llu source_dt95=%u render95=%u age50=%u age95=%u blocked=%u producer_late=%u\n",
        s->buffers,s->scene,s->mode,(unsigned long long)(p->produced[LAB_PAIRS]-p->produced[0]),
        lab_percentile(m->source,LAB_PAIRS,95),lab_percentile(p->render+1,LAB_PAIRS,95),
        age50,age95,p->blocked,p->late);
}

#endif
static int run(display *d,lab_session *s,int pad,unsigned *held,producer *p,metrics *m)
{
#ifdef LAB_RECOVERY13
    int after_mid=0;
#ifdef LAB_GEN20
    of_generation *stream=gpu_generation();
#elif defined(LAB_API18)
    of_pacing profile;
    if (!of_pacing_reset(&profile,phases[phase].automatic?OF_PACING_ADAPTIVE:OF_PACING_FIXED)) return 0;
#elif defined(LAB_INTEGRATED16)
    lab_profile profile={.automatic=phases[phase].automatic,.recovery=&m->recovery,.pacer=&m->pacer};
#endif
#else
#ifdef LAB_CONT52
    int after_mid=0;
#else
    unsigned enabled=s->mode!=DIRECT;
#endif
#endif
    unsigned n=s->mode==DIRECT?LAB_PAIRS:LAB_SAMPLES;
#ifdef LAB_BENCH9
    n=phases[phase].pairs*(s->mode==DIRECT?1:2);
#endif
#ifdef LAB_MULTI26
    unsigned factor=phases[phase].factor;
    if (!ngp_multiplier(factor) || phases[phase].pairs>LAB_PAIRS/(factor-1)) return 0;
    n=phases[phase].pairs*factor;
    if (n>LAB_SAMPLES) return 0;
#endif
    if (!producer_wait(p,0)) return 0;
    if (s->mode==BUFFERED && !producer_wait(p,1)) return 0;
    /* Give B one refresh plus 3 ms of slack before its midpoint is due. */
#ifdef LAB_SHARED5
    if (!p->gated)
#endif
    if (s->mode==PACED) sceKernelUsleep(19683);
    for (unsigned i=0;i<=n;i++) {
        uint64_t report[64]={0};
        if (pad>=0 && !scePadReadState(pad,report) && (report[0]>>32)) {
            unsigned buttons=(unsigned)report[0];
            if (buttons&0x2000) return -1;
#ifndef LAB_BENCH9
            if (s->mode!=DIRECT && (buttons & ~*held & 0x1000)) enabled^=1;
#endif
            *held=buttons;
        }
#ifdef LAB_RECOVERY13
#ifdef LAB_MULTI26
        unsigned part=i%factor;
        int final_added=part==factor-1;
        after_mid=i && !part;
        if (part==1) {
#else
        if (i && !after_mid) {
#endif
            unsigned id=m->counts[REAL]+1;
            if (!producer_wait(p,id)) return 0;
#ifdef LAB_GEN20
            of_pacing_action action=of_generation_source(stream,gpu_session(),id,p->render[id]);
            if (action==OF_PACING_INVALID) return 0;
#ifdef LAB_DEADLINE29
            if (action!=OF_PACING_X2) return 0;
#endif
            m->recovery=stream->timing.recovery;
            m->recovery.direct=action==OF_PACING_DIRECT;
#elif defined(LAB_API18)
            of_pacing_action action=of_pacing_source(&profile,id,p->render[id]);
            if (action==OF_PACING_INVALID) return 0;
#ifdef LAB_DEADLINE29
            if (action!=OF_PACING_X2) return 0;
#endif
            m->recovery=profile.recovery;
            m->recovery.direct=action==OF_PACING_DIRECT;
#elif defined(LAB_INTEGRATED16)
            if (!lab_profile_source(&profile,id,p->render[id])) return 0;
            if (phases[phase].pairs==5400 && id%900==0)
                LOG("sample phase=%u id=%u entries=%u returns=%u hangar=%llu graph=%llu\n",
                    phase,id,m->recovery.entries,m->recovery.returns,
                    (unsigned long long)viewer_bytes(0),(unsigned long long)graph_bytes());
#else
            if (phases[phase].automatic) lab_update_recovery(&m->recovery,id,p->render[id]);
#endif
        }
        if (!lab_recovery_plan(s,m->counts[REAL],m->recovery.direct,after_mid)) return 0;
#else
#ifdef LAB_CONT52
        s->mode=stream52.active?PACED:DIRECT;
        if (!lab_recovery_plan(s,m->counts[REAL],!stream52.active,after_mid)) return 0;
#else
        if (!lab_plan(s,enabled)) return 0;
#endif
#endif
        lab_frame f=s->pending;
        if (!producer_wait(p,f.a) || !producer_wait(p,f.b)) {
            LOG("history timeout tag=%u\n",f.tag);
            return 0;
        }
        uint64_t begin=sceKernelGetProcessTime();
        if (!handoff_begin(&d->ownership,f.slot)) return 0;
        int error=gpu_render(&f);
        if (error) {
            LOG("GPU render line=%d tag=%u\n",error,f.tag);
            return error<0?-2:0;
        }
        if (!handoff_gpu_complete(&d->ownership,f.slot)) return 0;
        uint64_t finished=sceKernelGetProcessTime();
        uint32_t *out=(uint32_t *)((char *)d->base+f.slot*STRIDE);
        if (!lab_check(out,&f,s->scene)) {
            LOG("GPU pixel mismatch tag=%u\n",f.tag);
            return 0;
        }
#ifdef LAB_NGP
        if (f.kind==MID) {
            m->mid_time[m->counts[MID]]=(uint32_t)(finished-begin);
            m->mid_signature=lab_signature(out);
#ifdef LAB_VISUAL33
            if (!visual33_score(&m->visual,f.b,out,m->mid_signature)) {
                LOG("visual readback mismatch id=%u\n",f.b);
                return 0;
            }
#endif
#ifdef LAB_MULTI26
#ifdef LAB_REFERENCE27
            if (!fraction_score(&m->quality27[part-1],f.b,part,out,m->mid_signature)) return 0;
#endif
            m->cost[part-1][f.b-1]=(uint32_t)(finished-begin);
            m->grid[part-1]=m->mid_signature;
            if (final_added) {
                unsigned unique=1;
                for (unsigned j=1;j<part;j++) for (unsigned k=0;k<j;k++)
                    if (m->grid[j]==m->grid[k]) unique=0;
                m->unique+=unique;
            }
#endif
#ifdef LAB_QUALITY15
            if (!quality_score(&m->quality,f.b,out,m->mid_signature)) {
                LOG("quality readback mismatch tag=%u\n",f.tag);
                return 0;
            }
#endif
            m->distinct+=lab_distinct();
        }
#endif
#ifdef LAB_VIEWER
        if (f.kind==REAL) {
            unsigned sig=lab_signature(out);
#ifdef LAB_REPLAY32
            if (sig!=replay_grid(f.b)) {
                LOG("replay mismatch phase=%u id=%u\n",phase,f.b);
                return 0;
            }
#endif
#ifdef LAB_CAPTURE23
            if (phase>=3 && sig!=bridge_grid(f.b)) {
                LOG("capture mismatch phase=%u id=%u\n",phase,f.b);
                return 0;
            }
#endif
            if (i && sig!=m->signature) ++m->changed;
            m->signature=sig;
        }
#endif
#ifdef LAB_RECOVERY13
        /* Retain B for the next pair, including the last Direct input. */
#ifdef LAB_MULTI26
        if (final_added) producer_release(p,f.b-1);
#else
        if (i && !after_mid) producer_release(p,f.b-1);
#endif
#else
#ifdef LAB_CONT52
        /* Keep B alive across DIRECT so the next pair can resume X2. */
        if (i && !after_mid) producer_release(p,f.b-1);
#else
        if (s->mode==DIRECT || f.kind!=REAL) producer_release(p,f.a);
#endif
#endif
#ifdef LAB_RECOVER54
        /* In the last few stable direct pairs, start the producer as soon
         * as its old slot retires. Pace it from the previous real flip. */
        unsigned prime_offset=0;
        if (STREAM_LAB>=54 && i && s->mode==DIRECT && p->gated &&
            f.b<phases[phase].pairs) {
#ifdef LAB_GUARD61
            prime_offset=lab_prime61_offset(p->render[f.b],stream52.recovery.stable_pairs);
#else
            if (stream52.recovery.stable_pairs>=LAB_DIRECT_RECOVERY54-LAB_PRIME54)
                prime_offset=7000;
#endif
        }
        int ahead=prime_offset!=0;
        if (ahead) __atomic_store_n(&p->due[f.b+1],m->previous+prime_offset,__ATOMIC_RELEASE);
#endif
        lab_overlay(out,s);
        __asm__ volatile("mfence" ::: "memory");
#ifdef LAB_BENCH9
        /* Direct is capped at every second refresh, even for a fast input. */
#ifdef LAB_RECOVERY13
        if (i && m->recovery.direct) {
#else
        if (i && s->mode==DIRECT) {
#endif
            uint64_t now=sceKernelGetProcessTime();
            if (now<m->previous+23000) sceKernelUsleep((unsigned)(m->previous+23000-now));
        }
#endif
#ifdef LAB_DISPLAY25
        /* Keep half-rate work off the immediately following refresh. */
        if (i && phases[phase].fps==30) {
            uint64_t now=sceKernelGetProcessTime();
            if (now<m->previous+22000) sceKernelUsleep((unsigned)(m->previous+22000-now));
        }
#endif
#ifdef LAB_VARIABLE30
        if (phase && f.kind==REAL && f.b>1 && rate_space(p->produced[f.b-1],p->produced[f.b])) {
            uint64_t now=sceKernelGetProcessTime();
            if (now<m->previous+22000) sceKernelUsleep((unsigned)(m->previous+22000-now));
        }
#endif
        uint64_t shown=0,submit=sceKernelGetProcessTime();
        unsigned previous=d->ownership.displayed;
        if (!handoff_queue(&d->ownership,f.slot,f.tag) ||
            !flip(d,(int)f.slot,f.tag,&shown,&m->fallback) ||
            !handoff_confirm(&d->ownership,f.tag) || !lab_confirm(s,f.tag)) return 0;
#ifdef LAB_AGC_V2
        if (f.kind==MID) {
            if (m->samples>=LAB_PAIRS) return 0;
            m->stages[AGC_STEPS][m->samples]=(uint32_t)(sceKernelGetProcessTime()-submit);
            for (unsigned j=0;j<AGC_STEPS;j++) m->stages[j][m->samples]=agc_time.us[j];
#ifdef LAB_AGC_V3
            if (agc_time.gpu_ticks && agc_time.gpu_ticks<=UINT32_MAX) {
                m->ticks[m->valid_ticks++]=(uint32_t)agc_time.gpu_ticks;
                m->tick_sum+=agc_time.gpu_ticks;
                m->submit_us+=agc_time.us[AGC_SEND]+agc_time.us[AGC_WAIT];
            }
            m->dispatches+=agc_time.dispatches;
            m->barriers+=agc_time.barriers;
            m->flushes+=agc_time.flushes;
            m->words+=agc_time.words;
#endif
            ++m->samples;
        }
#endif
        if (d->ownership.displayed!=f.slot || d->ownership.slot[f.slot]!=HANDOFF_DISPLAYED)
            return 0;
        if (previous<d->ownership.count) {
            if (d->ownership.slot[previous]!=HANDOFF_FREE) return 0;
            ++d->retired;
        }
        ++d->confirmed[f.slot];
        if (shown<submit || shown<=m->previous) {
            LOG("invalid clock tag=%u\n",f.tag);
            return 0;
        }
#ifdef LAB_GEN20
        unsigned offset=0;
        if (!i) {
            if (!of_generation_seed(stream,phases[phase].automatic?OF_PACING_ADAPTIVE:OF_PACING_FIXED,
                                    gpu_session(),0)) return 0;
#if defined(LAB_OGM40) || defined(LAB_LIVE41)
        } else {
            if (!ogm_presented(stream,gpu_session(),f.b,f.kind==MID,(unsigned)(finished-begin),
                               i>1?m->interval[i-2]:0,shown-m->previous,&offset)) return 0;
            m->pacer=stream->timing.pacer;
        }
#else
        } else if (f.kind==MID) {
            offset=of_generation_midpoint(stream,f.b,(unsigned)(finished-begin),
                                          i>1?m->interval[i-2]:0,shown-m->previous);
            if (!offset) return 0;
            m->pacer=stream->timing.pacer;
        } else if (!of_generation_real(stream,f.b)) return 0;
#endif
#endif
#ifdef LAB_SHARED5
#ifdef LAB_RECOVERY13
#ifdef LAB_MULTI26
        if (p->gated && f.b<phases[phase].pairs && (!i || final_added)) {
#else
        if (p->gated && f.b<phases[phase].pairs && (!i || m->recovery.direct || f.kind==MID)) {
#endif
#elif defined(LAB_RECOVER54)
        if (!ahead && p->gated && f.b<phases[phase].pairs && (!i || s->mode==DIRECT || f.kind==MID)) {
#elif defined(LAB_BENCH9)
        if (p->gated && f.b<phases[phase].pairs && (!i || s->mode==DIRECT || f.kind!=REAL)) {
#else
        if (p->gated && f.b<LAB_PAIRS && (!i || f.kind!=REAL)) {
#endif
            /* Prime immediately, then schedule relative to the confirmed flip. */
#if defined(LAB_RECOVERY13) && !defined(LAB_INTEGRATED16)
            uint64_t due=shown+(f.kind==MID?phases[phase].delay:0);
#elif defined(LAB_INTEGRATED16)
            uint64_t due=shown;
            if (f.kind==MID) {
#ifdef LAB_GEN20
                unsigned delay=offset;
#ifdef LAB_DEADLINE29
                /* Override only the producer clock after stream confirmation. */
                delay=phases[phase].delay;
                if (!delay) delay=lab_deadline_offset(f.b==1?0:m->delays[f.b-2],
                    shown-submit,i>1?m->interval[i-2]:0,shown-m->previous);
#endif
#elif defined(LAB_API18)
                unsigned delay=of_pacing_midpoint(&profile,f.b,(unsigned)(finished-begin),
                                                   i>1?m->interval[i-2]:0,shown-m->previous);
                m->pacer=profile.pacer;
#else
                unsigned delay=lab_profile_mid(&profile,f.b,(unsigned)(finished-begin),
                                               i>1?m->interval[i-2]:0,shown-m->previous);
#endif
                if (!delay) return 0;
#ifdef LAB_MULTI26
                m->delays[f.b-1]=delay;
#else
                m->delays[m->counts[MID]]=delay;
#endif
                due+=delay;
            }
#elif defined(LAB_ADAPTIVE11)
            uint64_t due=shown;
            if (i) {
                unsigned delay=phases[phase].delay;
#ifdef LAB_GUARD12
                if (phases[phase].guard) {
                    int late=shown-m->previous>25025 || (i>1 && m->interval[i-2]>25025);
                    delay=lab_guarded_delay(&m->pacer,p->render[f.b],(unsigned)(finished-begin),late);
                }
#endif
                if (!delay) delay=lab_next_delay(&m->pacer,p->render[f.b],
                                                (unsigned)(finished-begin));
                m->delays[f.b-1]=delay;
                due+=delay;
            }
#elif defined(LAB_LATENCY10)
            uint64_t due=shown+(i?phases[phase].delay:0);
#elif defined(LAB_DUAL7)
            uint64_t due=shown+(i?7500:0);
#else
            uint64_t due=shown+(i?13683:0);
#endif
#ifdef LAB_VARIABLE30
            /* Only the synthetic clock knows the next source rate. */
            if (f.b>1 && rate_reset(p->produced[f.b-1],p->produced[f.b])) {
                m->delays[f.b-1]=16000;
                due=shown+16000;
            }
            due=rate_due(f.b+1,p->due[f.b],due);
            if (!due) return 0;
#endif
            __atomic_store_n(&p->due[f.b+1],due,__ATOMIC_RELEASE);
        }
#endif
        if (!i) m->start=shown;
        else {
            m->interval[i-1]=(uint32_t)(shown-m->previous);
            m->wait[i-1]=(uint32_t)(shown-submit);
            m->compute[i-1]=(uint32_t)(finished-begin);
            if (f.kind==REAL) m->age[f.b-1]=(uint32_t)(shown-p->produced[f.b]);
#ifdef LAB_LATENCY10
#ifdef LAB_MULTI26
            if (part==1) m->source[f.b-1]=(uint32_t)(shown-p->produced[f.b]);
#else
            if (f.kind==MID || s->mode==DIRECT) m->source[f.b-1]=(uint32_t)(shown-p->produced[f.b]);
#endif
#endif
#ifdef LAB_RECOVERY13
            if (m->recovery.direct) {
                m->source[f.b-1]=m->age[f.b-1];
                ++m->direct_count;
            }
#ifdef LAB_DISPLAY25
            m->late+=m->interval[i-1]>25025u*(60/phases[phase].fps);
#else
            m->late+=m->interval[i-1]>(m->recovery.direct?41708u:25025u);
#endif
#else
            m->late+=m->interval[i-1]>(s->mode==DIRECT?41708u:25025u);
#endif
            ++m->counts[f.kind];
        }
        m->previous=shown;
#ifdef LAB_LOAD49
#ifdef LAB_CONT52
        after_mid=f.kind==MID;
        if (i && !after_mid) {
            unsigned mid=stream52.active?m->mid_time[m->counts[MID]-1]:0;
            if (d->pending || !observe52(STREAM_LAB,f.b,p->render[f.b],mid,
                                        (unsigned)(shown-m->last_real))) return 0;
        }
#endif
        if (!i || f.kind==REAL) {
            if (i && shown-m->last_real>41708) ++m->real_late;
            m->last_real=shown;
#ifdef LAB_CONT52
            if (f.b==phases[phase].pairs) { s->mode=PACED; return 1; }
#endif
        }
#endif
#ifdef LAB_RECOVERY13
        after_mid=f.kind==MID;
        if (!after_mid) {
#ifdef LAB_MULTI26
            if (i && shown-m->last_real>16683u*factor+8342u) ++m->real_late;
#elif defined(LAB_DISPLAY25)
            if (i && shown-m->last_real>41708u*(60/phases[phase].fps)) ++m->real_late;
#else
            if (i && shown-m->last_real>41708) ++m->real_late;
#endif
            m->last_real=shown;
            if (f.b==phases[phase].pairs) return 1;
        }
#endif
    }
    return 1;
}

static int compare_modes(display *d,unsigned n,int pad,unsigned *held)
{
    static producer p;
    unsigned slot=0;
#ifdef LAB_BENCH9
    LOG("memory " LAB_MEMORY_KEY "=%llu peak=%llu graph=%llu probe=%llu shared=%u output=%u\n",
        (unsigned long long)viewer_bytes(0),(unsigned long long)viewer_bytes(1),
        (unsigned long long)graph_bytes(),(unsigned long long)probe_bytes(),2*BR_STRIDE,n*STRIDE);
#ifdef LAB_DISPLAY25
    unsigned selected=33,rate=60;
    const unsigned budget=13500;
#endif
#if defined(LAB_AUTO51) && !defined(LAB_CONT52)
    lab_auto51 policy={0};
    unsigned active=2160,resident=2160;
    uint64_t last_shown=0;
#endif
    for (phase=0;phase<sizeof phases/sizeof phases[0];phase++) {
        unsigned scene=0,mode=phases[phase].mode;
#ifdef LAB_GPU19
        uint64_t completed=gpu_completed(),seeded=gpu_seeded();
#endif
#ifdef LAB_DISPLAY25
        unsigned flow=phases[phase].flow?phases[phase].flow:selected;
        unsigned w=phases[phase].width,h=phases[phase].height,fps=phases[phase].fps;
        if (d->pending || !of_display_supported(w,h,fps) || !bridge_extent(w,h) ||
            !ngp_flow(flow)) { LOG("mode failed phase=%u\n",phase); return 0; }
        if (rate!=fps && !checked("cadence",sceVideoOutSetFlipRate(d->video,fps==30))) return 0;
        rate=fps;
#elif defined(LAB_FLOW14)
#ifdef LAB_CONT52
        memset(&stream52,0,sizeof stream52);
        stream52.active=2160;
        if (d->pending || !ngp_flow(stream52.active)) return 0;
#elif defined(LAB_AUTO51)
        mode=active?PACED:DIRECT;
        uint64_t setup=sceKernelGetProcessTime();
        if (d->pending || (active && !ngp_flow(active))) return 0;
        if (active) resident=active;
        unsigned switch_us=(unsigned)(sceKernelGetProcessTime()-setup);
        LOG("extent phase=%u width=%u height=%u\n",phase,resident*16/9,resident);
#elif defined(LAB_GRAPH50)
        if (!ngp_flow(phases[phase].height)) { LOG("graph switch failed phase=%u\n",phase); return 0; }
        LOG("extent phase=%u width=%u height=%u\n",phase,phases[phase].height*16/9,phases[phase].height);
#else
        if (!ngp_flow(phases[phase].flow)) { LOG("graph switch failed phase=%u\n",phase); return 0; }
#endif
#endif
#ifdef LAB_CAPTURE23
        unsigned lab=phase<3?21:phase<7?22:23;
        bridge_application(lab);
#endif
#ifdef LAB_REFERENCE27
#ifdef LAB_X2_28
        unsigned step=phase<4?12:48;
        if (phases[phase].factor!=2 || !gpu_correction(phase%4)) return 0;
#else
        unsigned step=phase<3?12:48;
#endif
        if (!fraction_begin(phases[phase].factor,step)) return 0;
#endif
#ifdef LAB_REPLAY32
        if (!replay_load(phase)) { LOG("replay load failed phase=%u\n",phase); return 0; }
#endif
#ifdef LAB_LOAD49
        if (!bridge_target49(phases[phase].target)) return 0;
#endif
        if (!bridge_phase(phases[phase].pairs,phases[phase].repeat)) return 0;
#ifdef LAB_QUALITY15
        quality_begin(phases[phase].step);
#endif
#ifdef LAB_LATENCY10
        viewer_lighting(phases[phase].lighting);
#endif
        lab_session s={.buffers=n,.mode=mode,.first_slot=slot,.first_tag=1+phase*(LAB_SAMPLES+1)};
        LOG("begin phase=%u mode=%u pairs=%u repeat=%u\n",phase,mode,
            phases[phase].pairs,phases[phase].repeat);
#ifdef LAB_DISPLAY25
        LOG("profile phase=%u flow=%u bytes=%llu\n",phase,flow,(unsigned long long)graph_bytes());
#elif defined(LAB_FLOW14)
        LOG("profile phase=%u flow=%u bytes=%llu\n",phase,phases[phase].flow,
            (unsigned long long)graph_bytes());
#endif
#else
    for (unsigned scene=0;scene<SCENES;scene++) for (unsigned mode=0;mode<MODES;mode++) {
#ifdef LAB_BRIDGE
        if (bridge_mode() && (scene || mode!=PACED)) continue;
#endif
        lab_session s={.buffers=n,.scene=scene,.mode=mode,.first_slot=slot,
                       .first_tag=1+((n-2)*SCENES*MODES+scene*MODES+mode)*250};
#endif
        static metrics m;
        memset(&m,0,sizeof m);
        memset(&p,0,sizeof p);
        p.scene=scene;
#ifdef LAB_PORTABLE17
        p.load_period=phases[phase].repeat;
#endif
#ifdef LAB_SHARED5
        p.gated=bridge_mode()!=0;
#endif
        if (!producer_start(&p)) { LOG("producer start failed\n"); return 0; }
        int result=run(d,&s,pad,held,&p,&m);
        if (!producer_stop(&p) || result==-2 || p.error<0) return -2;
        if (p.error) { LOG("source failed line=%d\n",p.error); return 0; }
        if (result!=1) return result;
#ifdef LAB_VARIABLE30
        if (m.counts[REAL]!=phases[phase].pairs || m.counts[MID]!=phases[phase].pairs) return 0;
        rate_summary(&m,&p);
#ifdef LAB_VISUAL33
        if (m.visual.frames!=phases[phase].pairs) return 0;
        for (unsigned i=0;i<V33_COUNT;i++) {
            const visual33_region *q=m.visual.regions+i;
            if (q->samples) LOG("visual phase=%u region=%u frames=%u samples=%u error=%u blend=%u large=%u blend_large=%u\n",
                phase,i,m.visual.frames,q->samples,q->error,q->blend,q->large,q->blend_large);
        }
#endif
#endif
#ifdef LAB_CONT52
        if (m.counts[REAL]!=phases[phase].pairs || m.counts[MID]!=m.samples) return 0;
        report52(STREAM_LAB);
#endif
        summary(&m,&s,s.shown-1,&p);
#if defined(LAB_AUTO51) && !defined(LAB_CONT52)
        unsigned pairs=phases[phase].pairs;
        unsigned observed=p.render[(pairs*95+99)/100];
        unsigned next=lab_auto51_update(&policy,observed,m.real_late,pairs);
        LOG("auto phase=%u active=%u next=%u stable=%u switch_us=%u gap_us=%llu\n",
            phase,active,next,policy.stable_windows,switch_us,
            (unsigned long long)(last_shown?m.start-last_shown:0));
        last_shown=m.previous;
        active=next;
#endif
#ifdef LAB_AGC_V2
#ifndef LAB_CONT52
        if (m.samples!=(mode==DIRECT?0:phases[phase].pairs)) return 0;
#endif
        for (unsigned pct=50;pct<=95;pct+=45) {
            unsigned t[AGC_STEPS+1];
            for (unsigned j=0;j<=AGC_STEPS;j++)
                t[j]=lab_percentile(m.stages[j],m.samples,pct);
            LOG("stages phase=%u pct=%u n=%u prep=%u input=%u record=%u cache=%u send=%u wait=%u finish=%u output=%u flip=%u\n",
                phase,pct,m.samples,t[VK_PREP],t[VK_IN],t[AGC_RECORD],t[AGC_CACHE],t[AGC_SEND],
                t[AGC_WAIT],t[VK_FINISH],t[VK_OUT],t[AGC_STEPS]);
        }
#ifdef LAB_AGC_V3
        unsigned ticks50=lab_percentile(m.ticks,m.valid_ticks,50);
        unsigned ticks95=lab_percentile(m.ticks,m.valid_ticks,95);
        LOG("gpu phase=%u valid=%u ticks50=%u ticks95=%u ticks_sum=%llu submit_us=%llu dispatches=%u barriers=%u flushes=%u words=%u\n",
            phase,m.valid_ticks,ticks50,ticks95,(unsigned long long)m.tick_sum,
            (unsigned long long)m.submit_us,m.dispatches,m.barriers,m.flushes,m.words);
#if defined(LAB_LOAD49) && !defined(LAB_CONT52)
        LOG("load phase=%u target=%u rounds=%u real_late=%u\n",phase,phases[phase].target,
            bridge_load49_rounds(),m.real_late);
#endif
#endif
#endif
#ifdef LAB_MULTI26
        unsigned x=phases[phase].factor,count=phases[phase].pairs;
        if (m.counts[REAL]!=count || m.counts[MID]!=count*(x-1)) return 0;
        LOG("multi phase=%u factor=%u unique=%u first=%08x second=%08x third=%08x p1=%u p2=%u p3=%u\n",
            phase,x,m.unique,m.grid[0],m.grid[1],m.grid[2],lab_percentile(m.cost[0],count,95),
            x>2?lab_percentile(m.cost[1],count,95):0,x>3?lab_percentile(m.cost[2],count,95):0);
#endif
#ifdef LAB_GPU19
        LOG("interpolation phase=%u completed=%llu seeded=%llu\n",phase,
            (unsigned long long)(gpu_completed()-completed),(unsigned long long)(gpu_seeded()-seeded));
#endif
#ifdef LAB_GEN20
        const of_generation *stream=gpu_generation();
        LOG("generation phase=%u confirmed=%u midpoints=%u direct=%u ready=%u\n",
            phase,stream->confirmed,stream->midpoints,stream->direct,stream->stage==OF_GEN_READY);
#endif
#ifdef LAB_CAPTURE23
        LOG("capture phase=%u lab=%u frames=%u verified=%u ticks=%u span=%llu\n",phase,lab,
            bridge_captured(),lab==21?0:m.counts[REAL]+1,bridge_ticks(),(unsigned long long)bridge_span());
#endif
#ifdef LAB_DISPLAY25
        /* summary has sorted these timing arrays. */
        unsigned sample=(phases[phase].pairs*95+99)/100;
        if (m.counts[MID]!=phases[phase].pairs) return 0;
        unsigned render95=p.render[sample],mid95=m.mid_time[sample-1];
        selected=of_display_flow(flow,render95,mid95,budget);
        if (!selected) return 0;
        LOG("display phase=%u lab=%u width=%u height=%u fps=%u budget=%u work=%u next=%u\n",
            phase,phases[phase].flow?25:24,w,h,fps,budget,render95+mid95,selected);
#endif
#ifdef LAB_REFERENCE27
#ifdef LAB_X2_28
        LOG("correction phase=%u filter=%u\n",phase,phase%4);
#endif
        for (unsigned j=0;j<x-1;j++) {
            const fraction_stats *q=&m.quality27[j];
            if (q->frames!=count) return 0;
            LOG("fraction phase=%u step=%u part=%u frames=%u samples=%u error=%u blend=%u moving=%u echo=%u ref_sig=%08x\n",
                phase,step,j+1,q->frames,q->samples,q->error,q->blend,q->moving,q->echo,q->signature);
            LOG("panel phase=%u part=%u covered=%u cover_error=%u revealed=%u reveal_error=%u\n",
                phase,j+1,q->covered,q->cover_error,q->revealed,q->reveal_error);
        }
#endif
        /* The last slot stays on screen while the next phase primes history. */
        slot=(slot+s.shown)%n;
    }
    return 1;
}

#ifdef LAB_INIT59
#include "native_graph/init59.h"
#endif
int main(void)
{
#ifdef LAB_INIT59
    LOG("build=59 standalone AGC synthetic probe\n");
    int32_t probe_result=lab_init59_run();
    LOG("init59 status=%d\n",probe_result);
    LOG("%s requesting shell exit\n",probe_result?"FAIL":"COMPLETE");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
#endif
#ifdef LAB_HDR_EXPERIMENT
    LOG("synthetic linear RGB 0..7.5, FP16 H=1, 4K graph, 1080p SDR output\n");
#endif
#ifdef LAB_LIVE41
    LOG("build=41 SPONZA LSFG 4.0 dual Vulkan live OGM X2\n");
#elif defined(LAB_OGM40)
    LOG("build=40 CAPTURE LSFG 4.0 dual Vulkan OGM X2\n");
#elif defined(LAB_VISUAL33)
    LOG("build=33 CAPTURE LSFG 4.0 dual Vulkan visual X2\n");
#elif defined(LAB_REPLAY32)
    LOG("build=32 CAPTURE LSFG 4.0 dual Vulkan SDR replay X2\n");
#elif defined(LAB_UHD31)
    LOG("build=31 SPONZA LSFG 4.0 dual Vulkan UHD fixture X2\n");
#elif defined(LAB_VARIABLE30)
    LOG("build=30 SPONZA LSFG 4.0 dual Vulkan variable X2\n");
#elif defined(LAB_DEADLINE29)
    LOG("build=29 SPONZA LSFG 4.0 dual Vulkan X2 latency\n");
#elif defined(LAB_X2_28)
    LOG("build=28 SPONZA LSFG 4.0 dual Vulkan X2 occlusion\n");
#elif defined(LAB_REFERENCE27)
    LOG("build=27 SPONZA LSFG 4.0 dual Vulkan fractional quality\n");
#elif defined(LAB_MULTI26)
    LOG("build=26 SPONZA LSFG 4.0 dual Vulkan X2 X3 X4\n");
#elif defined(LAB_DISPLAY25)
    LOG("build=25 SPONZA LSFG 4.0 dual Vulkan display\n");
#elif defined(LAB_CAPTURE23)
    LOG("build=23 MIXED LSFG 4.0 dual Vulkan capture\n");
#elif defined(LAB_GEN20)
    LOG("build=20 " LAB_NAME " LSFG 4.0 dual Vulkan generation\n");
#elif defined(LAB_GPU19)
    LOG("build=19 " LAB_NAME " LSFG 4.0 dual Vulkan interpolation\n");
#elif defined(LAB_API18)
    LOG("build=18 " LAB_NAME " LSFG 4.0 dual Vulkan pacing\n");
#elif defined(LAB_PORTABLE17)
    LOG("build=17 " LAB_NAME " LSFG 4.0 dual Vulkan portable\n");
#elif defined(LAB_INTEGRATED16)
    LOG("build=16 HANGAR RT LSFG 4.0 dual Vulkan integrated\n");
#elif defined(LAB_QUALITY15)
#ifdef LAB_AGC_V3
#ifdef LAB_GRAPH50
#ifdef LAB_NATIVE56
    LOG("build=55 HANGAR RT LSFG 4.0 native AGC quality\n");
#else
    LOG("build=50 HANGAR RT LSFG 4.0 Vulkan+AGC3 quality\n");
#endif
#else
    LOG("build=15 HANGAR RT LSFG 4.0 Vulkan+AGC3 quality\n");
#endif
    LOG("variant tiled=0 barriers=1\n");
#else
    LOG("build=15 HANGAR RT LSFG 4.0 dual Vulkan quality\n");
#endif
#elif defined(LAB_FLOW14)
#ifdef LAB_AGC_V3
#ifdef LAB_LOAD49
#ifdef LAB_GRAPH50
#ifdef LAB_CONT52
#ifdef LAB_NATIVE56
    LOG("build=%u HANGAR RT LSFG 4.0 native AGC presenter\n",STREAM_LAB);
#elif defined(LAB_SOLO54)
    LOG("build=54 HANGAR RT LSFG 4.0 Vulkan+AGC3 solo\n");
#elif defined(LAB_RECOVER54)
    LOG("build=54 HANGAR RT LSFG 4.0 Vulkan+AGC3 recovery\n");
#else
    LOG("build=52 HANGAR RT LSFG 4.0 Vulkan+AGC3 continuous\n");
#endif
#elif defined(LAB_AUTO51)
    LOG("build=51 HANGAR RT LSFG 4.0 Vulkan+AGC3 auto\n");
#else
    LOG("build=50 HANGAR RT LSFG 4.0 Vulkan+AGC3 load\n");
#endif
#else
    LOG("build=49 HANGAR RT LSFG 4.0 Vulkan+AGC3 load\n");
#endif
#elif defined(LAB_GRAPH50)
    LOG("build=50 HANGAR RT LSFG 4.0 Vulkan+AGC3 timing\n");
#else
    LOG("build=14 HANGAR RT LSFG 4.0 Vulkan+AGC3 flow\n");
#endif
#ifdef LAB_AGC_TILED
    const unsigned tiled=1;
#else
    const unsigned tiled=0;
#endif
#ifdef LAB_AGC_BARRIERS
    const unsigned barriers=1;
#else
    const unsigned barriers=0;
#endif
    LOG("variant tiled=%u barriers=%u\n",tiled,barriers);
#elif defined(LAB_AGC_V2)
    LOG("build=14 HANGAR RT LSFG 4.0 Vulkan+AGC2 flow\n");
#elif defined(LAB_AGC14)
    LOG("build=14 HANGAR RT LSFG 4.0 Vulkan+AGC flow\n");
#else
    LOG("build=14 HANGAR RT LSFG 4.0 dual Vulkan flow\n");
#endif
#elif defined(LAB_RECOVERY13)
    LOG("build=13 HANGAR RT LSFG 4.0 dual Vulkan recovery\n");
#elif defined(LAB_GUARD12)
    LOG("build=12 HANGAR RT LSFG 4.0 dual Vulkan guarded\n");
#elif defined(LAB_ADAPTIVE11)
    LOG("build=11 HANGAR RT LSFG 4.0 dual Vulkan adaptive\n");
#elif defined(LAB_LATENCY10)
    LOG("build=10 HANGAR RT LSFG 4.0 dual Vulkan latency\n");
#elif defined(LAB_BENCH9)
    LOG("build=9 HANGAR RT LSFG 4.0 dual Vulkan benchmark\n");
#elif defined(LAB_RENDERER8)
    LOG("build=8 " LAB_NAME " LSFG 4.0 dual Vulkan X2 SDR\n");
#elif defined(LAB_DUAL7)
    LOG("build=7B " LAB_NAME " LSFG 4.0 dual Vulkan X2 SDR\n");
#elif defined(LAB_GPU7)
    LOG("build=7A " LAB_NAME " LSFG 4.0 NGP1 3840x2160 flow=50 X2 SDR\n");
#elif defined(LAB_NGP)
    LOG("build=7 " LAB_NAME " LSFG 4.0 NGP1 3840x2160 flow=50 X2 SDR\n");
#elif defined(LAB_VIEWER)
    LOG("build=4 " LAB_NAME " final BGRA8 DIRECT BUFFERED PACED 1920x1080 SDR\n");
#else
    LOG("build=3 GPU sources DIRECT BUFFERED PACED 1920x1080 SDR\n");
#endif
    int user,pad=-1,result=1;
    unsigned held=0;
    sceUserServiceInitialize(NULL);
    if (!sceUserServiceGetInitialUser(&user) && scePadInit()>=0)
        pad=scePadOpen(user,0,0,NULL);
    if (pad<0) LOG("automatic only, pad unavailable\n");
    int error=gpu_open();
    if (error) { LOG("GPU init line=%d\n",error); result=0; }
    unsigned first=2,last=4;
#ifdef LAB_BRIDGE
    int route=error?0:bridge_connect();
#ifdef LAB_VARIABLE30
    LOG("surface=30 route=%d distinct_devices=%d\n",route,route==30);
#elif defined(LAB_DEADLINE29)
    LOG("surface=29 route=%d distinct_devices=%d\n",route,route==29);
#elif defined(LAB_X2_28)
    LOG("surface=28 route=%d distinct_devices=%d\n",route,route==28);
#elif defined(LAB_REFERENCE27)
    LOG("surface=27 route=%d distinct_devices=%d\n",route,route==27);
#elif defined(LAB_MULTI26)
    LOG("surface=26 route=%d distinct_devices=%d\n",route,route==26);
#elif defined(LAB_DISPLAY25)
    LOG("surface=25 route=%d distinct_devices=%d\n",route,route==25);
#elif defined(LAB_CAPTURE23)
    LOG("surface=23 route=%d distinct_devices=%d\n",route,route==23);
#elif defined(LAB_GEN20)
    LOG("surface=20 route=%d distinct_devices=%d\n",route,route==20);
#elif defined(LAB_GPU19)
    LOG("surface=19 route=%d distinct_devices=%d\n",route,route==19);
#elif defined(LAB_API18)
    LOG("surface=18 route=%d distinct_devices=%d\n",route,route==18);
#elif defined(LAB_PORTABLE17)
    LOG("surface=17 route=%d distinct_devices=%d\n",route,route==17);
#elif defined(LAB_INTEGRATED16)
    LOG("surface=16 route=%d distinct_devices=%d\n",route,route==16);
#elif defined(LAB_QUALITY15)
#ifdef LAB_NATIVE56
    LOG("surface=55 route=%d presenter=AGC\n",route);
#else
    LOG("surface=15 route=%d distinct_devices=%d\n",route,route==15);
#endif
#elif defined(LAB_FLOW14)
#ifdef LAB_NATIVE56
    LOG("surface=56 route=%d presenter=AGC\n",route);
#else
    LOG("surface=14 route=%d distinct_devices=%d\n",route,route==14);
#endif
#elif defined(LAB_RECOVERY13)
    LOG("surface=13 route=%d distinct_devices=%d\n",route,route==13);
#elif defined(LAB_GUARD12)
    LOG("surface=12 route=%d distinct_devices=%d\n",route,route==12);
#elif defined(LAB_ADAPTIVE11)
    LOG("surface=11 route=%d distinct_devices=%d\n",route,route==11);
#elif defined(LAB_LATENCY10)
    LOG("surface=10 route=%d distinct_devices=%d\n",route,route==10);
#elif defined(LAB_BENCH9)
    LOG("surface=9 route=%d distinct_devices=%d\n",route,route==9);
#elif defined(LAB_RENDERER8)
    LOG("surface=8 route=%d distinct_devices=%d\n",route,route==8);
#elif defined(LAB_DUAL7)
    LOG("surface=7B route=%d distinct_devices=%d\n",route,route==7);
#endif
#ifndef LAB_SHARED5
    LOG("surface=4 route=%d LSFG 4.0\n",route);
#endif
    if (route<0) result=0;
#ifdef LAB_GPU7
    if (!route) result=0;
#endif
    if (route>0) first=last=3;
#ifdef LAB_IMPORT6
    if (route>0) {
        int rc=gpu_import_history(bridge_pages(),BR_STRIDE);
#ifdef LAB_NATIVE56
        LOG("route=%d input=shared import_error_line=%d\n",route,rc);
#else
        LOG("route=%d input=%s import_error_line=%d\n",route,rc?"copy":"import",rc);
#endif
#ifdef LAB_GPU7
        if (rc) result=0;
#endif
    }
#endif
#endif
    for (unsigned n=first;n<=last && result==1;n++) {
        display d={.video=-1};
        LOG("opening buffers=%u stride=%u\n",n,(unsigned)STRIDE);
        result=0;
        if (open_display(&d,n)) {
            error=gpu_attach(d.base,STRIDE,n);
#ifdef LAB_NATIVE56
            if (error<0) { LOG("unresolved AGC conversion, retaining mappings\n"); goto leave; }
#endif
            if (error) LOG("GPU attach line=%d\n",error);
            else result=compare_modes(&d,n,pad,&held);
            if (result==-2 || d.pending) {
                LOG("unresolved worker, GPU work or flip, retaining mappings\n");
                result=0;
                goto leave;
            }
        }
        gpu_detach();
        if (!close_display(&d)) result=0;
#ifdef LAB_NGP
        if (result==1)
            LOG("handoff buffers=%u slots=%u/%u/%u/%u retired=%u blank=confirmed\n",
                n,d.confirmed[0],d.confirmed[1],d.confirmed[2],d.confirmed[3],d.retired);
#endif
    }
    gpu_close();
#ifdef LAB_BRIDGE
    if (result==1 && route && !bridge_finish()) result=0;
    bridge_close();
#endif
leave:
    if (pad>=0) scePadClose(pad);
    LOG("%s requesting shell exit\n",result==1?"COMPLETE":result<0?"STOP":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
#endif
