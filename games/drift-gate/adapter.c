/* External game adapter. Only the installed SDK header is required. */
#include "adapter.h"
#include "game.h"
#include <stdio.h>
#include <string.h>

enum { N=64, D=128, SIZE=D*D, FRAMES=60 };
struct surface {
    uint32_t pixels[SIZE];
    unsigned tag;
    uint64_t target;
    of_fsr_kind kind;
};
struct run {
    const drift_platform *platform;
    float scene[4*N*N], depth[N*N], motion[2*N*N];
    float color[4*SIZE], hud[4*SIZE], real[4*SIZE], generated[4*SIZE];
    float previous[4*SIZE];
    double real_error;
    unsigned outside, changed, prepared;
    struct surface slots[2];
    unsigned mode, head, count, armed, shown, misses, late, clipped, invalid, failed;
    uint64_t start, first, last, shortest, longest, latency, gpu, peak, ready;
};
static struct run r;

static uint64_t clock_us(void *user)
{
    return ((struct run *)user)->platform->now();
}

static unsigned encode(float value)
{
    if (!(value >= -65504.f && value <= 65504.f)) { ++r.invalid; return 0; }
    if (value < 0 || value > 1) ++r.clipped;
    if (value <= 0) return 0;
    if (value >= 1) return 255;
    return (unsigned)(255*__builtin_sqrtf(value)+.5f);
}

static uint64_t queue(void *user, const of_fsr_slot *slot)
{
    struct run *a = user;
    if (a->count>=2 || a->failed) return 0;
    const float *scene = slot->scene ? slot->scene : a->color;
    const float *overlay = slot->overlay ? slot->overlay : a->hud;
    struct surface *s = a->slots + a->count;
    int small = a->mode==OF_NATIVE_AA && slot->kind==OF_REAL;
    for (unsigned i=0; i<SIZE; ++i) {
        const float *p = scene + 4*(small ? (i/D/2*N + i%D/2) : i);
        const float *h = overlay + 4*i;
        uint32_t rgb = 0xff000000;
        for (unsigned c=0; c<3; ++c) {
            float value = p[c]*(1-h[3])+h[c]*h[3];
            float current = a->color[4*i+c];
            if (slot->kind==OF_GENERATED) {
                float previous = a->previous[4*i+c];
                if ((p[c]>previous+.05f && p[c]>current+.05f) ||
                    (p[c]<previous-.05f && p[c]<current-.05f)) ++a->outside;
                if (p[c]!=current) ++a->changed;
            } else {
                float difference = p[c]-current;
                a->real_error += difference<0 ? -difference : difference;
            }
            rgb |= encode(value) << (16-8*c);
        }
        s->pixels[i] = rgb;
    }
    s->tag = 1000 + 200*a->mode + 2*(unsigned)slot->id + (slot->kind!=OF_GENERATED);
    s->kind = slot->kind;
    s->target = slot->target_us;
    ++a->count;
    return s->tag;
}

static of_fsr_status retire(void *user, uint64_t tag)
{
    struct run *a = user;
    if (a->failed || a->head>=a->count) return OF_FAILED;
    struct surface *s = a->slots + a->head;
    if (s->tag != tag) return OF_PENDING;
    uint64_t t = clock_us(user);
    if (t > s->target+500000) goto fail;
    if (!a->armed) {
        if (!a->prepared) {
            a->platform->prepare(s->pixels);
            a->prepared = 1;
        }
        if (clock_us(user) < s->target) return OF_PENDING;
        if (!a->platform->show(s->tag)) goto fail;
        a->armed = 1;
    }
    if (!a->platform->shown(s->tag)) return OF_PENDING;
    t = clock_us(user);
    if (!a->shown) a->first = t;
    else {
        uint64_t interval = t-a->last;
        if (interval<a->shortest) a->shortest = interval;
        if (interval>a->longest) a->longest = interval;
    }
    if (t > s->target+16684) ++a->late;
    if (s->kind!=OF_GENERATED) a->latency += t-a->start;
    a->last = t;
    ++a->shown;
    ++a->head;
    a->armed = a->prepared = 0;
    return OF_FSR_OK;
fail:
    a->failed = 1;
    return OF_FAILED;
}

static of_fsr_image image(void *data, unsigned side, of_fsr_format format, int output)
{
    return (of_fsr_image){data,1,{side,side},format,OF_LINEAR,
        output ? OF_STORAGE : OF_SAMPLE, output ? OF_WRITABLE : OF_READABLE};
}

static int frame(of_fsr_radv_session *session, of_fsr_context *ctx, drift_game *game, unsigned id)
{
    r.start = clock_us(&r);
    int reset = drift_step(game,drift_replay(id-1));
    memcpy(r.previous,r.color,sizeof r.previous);
    drift_render(game,r.scene,r.depth,r.motion,r.color,r.hud);
    r.ready = id;
    r.head = r.count = 0;
    unsigned side = r.mode==OF_NATIVE_AA ? N : D;
    int fg = r.mode==OF_FG || r.mode==OF_COMBINED;
    of_fsr_frame f = {.version=OF_FSR_VERSION,.size=sizeof f,.view=1,.id=id,.mode=(of_fsr_mode)r.mode,
        .time_us=id*16000,.delta_us=16000,.render={N,N},.display={side,side},
        .depth_range=OF_FORWARD,.direction=OF_TO_PREVIOUS,.motion_scale={1,1},
        .near_z=1,.far_z=100,.vertical_fov=1.57079633f,.meters_per_unit=1,.pre_exposure=1,
        .ready_fence=&r.ready,.ready_value=id,.reset=reset,.ui=fg?OF_OVERLAY:OF_NO_UI};
    f.color = r.mode==OF_FG ? image(r.color,D,OF_RGBA32F,0) : image(r.scene,N,OF_RGBA32F,0);
    f.depth = image(r.depth,N,OF_R32F,0);
    f.motion = image(r.motion,N,OF_RG32F,0);
    f.real_output = image(r.real,side,OF_RGBA32F,1);
    if (fg) {
        f.generated_output = image(r.generated,D,OF_RGBA32F,1);
        f.overlay = image(r.hud,D,OF_RGBA32F,0);
    }
    of_fsr_schedule schedule = {OF_FSR_VERSION,sizeof schedule,r.start+27000,clock_us,queue,retire};
    of_fsr_status status;
    if (r.mode==OF_BYPASS) {
        if (of_fsr_submit(ctx,&f)!=OF_FSR_OK) return 0;
        of_fsr_slot slot = {1,id,schedule.real_us,OF_ORIGINAL,NULL,r.hud};
        uint64_t ticket = queue(&r,&slot);
        if (!ticket) return 0;
        while ((status=retire(&r,ticket))==OF_PENDING) r.platform->sleep(150);
        return status==OF_FSR_OK;
    }
    if (of_fsr_schedule_frame(ctx,&f,&schedule)!=OF_FSR_OK) return 0;
    while ((status=of_fsr_poll(ctx))==OF_PENDING) r.platform->sleep(150);
    of_fsr_report report = {.version=OF_FSR_VERSION,.size=sizeof report};
    if (status!=OF_FSR_OK || of_fsr_get_report(ctx,&report)!=OF_FSR_OK ||
        report.real!=OF_PRESENTED || report.fallback || report.id!=id) return 0;
    if (fg && id>1 && report.generated!=OF_PRESENTED) {
        if (report.generated!=OF_MISSED) return 0;
        ++r.misses;
    }
    uint64_t gpu;
    if (of_fsr_radv_metrics(session,&gpu,&r.peak)!=OF_FSR_OK) return 0;
    r.gpu += gpu;
    return 1;
}

int drift_run(of_fsr_radv_session *session, const drift_platform *platform, of_fsr_mode mode)
{
    char line[256];
    drift_game game;
    drift_init(&game);
    memset(&r,0,sizeof r);
    r.mode = mode;
    r.platform = platform;
    r.shortest = UINT64_MAX;
    of_fsr_context *ctx = NULL;
    of_fsr_status status = of_fsr_radv_create(session,1,&r,mode,&ctx);
    unsigned i=0;
    uint64_t begin=platform->now();
    uint64_t elapsed=0;
    if (status==OF_FSR_OK) {
        for (; i<FRAMES; ++i) if (!frame(session,ctx,&game,i+1)) break;
        elapsed=platform->now()-begin;
        status = of_fsr_destroy(&ctx);
    }
    int ok = status==OF_FSR_OK && i==FRAMES && game.score==1 && !game.crashed &&
        !r.failed && !r.invalid && r.shown==FRAMES+((mode==OF_FG || mode==OF_COMBINED)?FRAMES-1-r.misses:0)
        && (mode==OF_BYPASS || (r.peak && r.gpu));
    snprintf(line,sizeof line,"[OpenFrame] drift mode=%u status=%u frames=%u shown=%u missed=%u late=%u score=%u clipped=%u invalid=%u result=%s\n",
             r.mode,(unsigned)status,i,r.shown,r.misses,r.late,game.score,r.clipped,r.invalid,ok?"PASS":"FAIL");
    platform->log(line);
    snprintf(line,sizeof line,"[OpenFrame] drift mode=%u elapsed=%u span=%u min=%u max=%u latency=%u gpuNs=%u peak=%u host=%u\n",
             r.mode,(unsigned)elapsed,(unsigned)(r.last-r.first),(unsigned)r.shortest,(unsigned)r.longest,
             (unsigned)(r.latency/FRAMES),(unsigned)(r.gpu/FRAMES),(unsigned)r.peak,(unsigned)sizeof r);
    platform->log(line);
    snprintf(line,sizeof line,"[OpenFrame] drift mode=%u realMaeE6=%u outside=%u changed=%u\n",
             r.mode,(unsigned)(r.real_error*1000000/(FRAMES*SIZE*3)+.5),r.outside,r.changed);
    platform->log(line);
    return ok;
}
