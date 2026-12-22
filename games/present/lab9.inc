#ifdef LAB_VARIABLE30
#include "variable.h"
#include "deadline.h"
#define LAB_MEMORY_KEY "renderer"
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard; } phases[]={
    {PACED,RATE_TOTAL,0,0,0,33,0,0},
#ifdef LAB_VISUAL33
    {PACED,RATE_TOTAL,0,0,0,33,0,0},
    {PACED,RATE_TOTAL/2,0,0,0,33,0,0},
    {PACED,RATE_TOTAL/2,0,0,0,33,0,0}
#else
    {PACED,RATE_TOTAL,0,0,0,33,0,0}
#endif
};
#elif defined(LAB_DEADLINE29)
#include "deadline.h"
#define LAB_MEMORY_KEY "renderer"
/* Fixed X2 stream. Zero selects flip feedback in the application. */
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard; } phases[]={
    {PACED,90,0,0,7500,33,0,0},
    {PACED,90,0,0,16000,33,0,0},
    {PACED,90,0,0,18000,33,0,0},
    {PACED,90,0,0,20000,33,0,0},
    {PACED,90,0,0,21000,33,0,0},
    {PACED,90,0,0,22000,33,0,0},
    {PACED,300,0,0,7500,33,0,0},
    {PACED,300,0,0,16000,33,0,0},
    {PACED,300,0,0,0,33,0,0},
    {PACED,300,0,0,0,33,0,0}
};
#elif defined(LAB_MULTI26)
#define LAB_MEMORY_KEY "renderer"
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard,factor; } phases[]={
#ifdef LAB_X2_28
    /* Baseline, edge, background and patch refinement at each speed. */
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,2}
#elif defined(LAB_REFERENCE27)
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,3},
    {PACED,48,0,0,7500,33,0,0,4},
    {PACED,48,0,0,7500,33,0,0,2},
    {PACED,48,0,0,7500,33,0,0,3},
    {PACED,48,0,0,7500,33,0,0,4}
#else
    {PACED,120,0,0,7500,33,0,0,2},
    {PACED,120,0,0,7500,33,0,0,3},
    {PACED,120,0,0,7500,33,0,0,4}
#endif
};
#elif defined(LAB_DISPLAY25)
#include <openframe/display.h>
#define LAB_MEMORY_KEY "renderer"
/* Lab 24 uses fixed producer timing to isolate the Flow controller.
 * Lab 25 pins Flow 33 to isolate input extent and flip divisor. */
static const struct {
    unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard,width,height,fps;
} phases[]={
    {PACED,120,1,0,7500,0,0,0,1920,1080,60},
    {PACED,120,3,0,7500,0,0,0,1920,1080,60},
    {PACED,120,3,0,7500,0,0,0,1920,1080,60},
    {PACED,120,1,0,7500,0,0,0,1920,1080,60},
    {PACED,120,1,0,7500,0,0,0,1920,1080,60},
    {PACED,120,1,0,7500,0,0,0,1920,1080,60},
    {PACED,120,1,0,7500,33,0,0,1280,720,30},
    {PACED,120,1,0,7500,33,0,0,1280,720,60},
    {PACED,120,1,0,7500,33,0,0,1600,900,30},
    {PACED,120,1,0,7500,33,0,0,1600,900,60},
    {PACED,120,1,0,7500,33,0,0,1920,1080,30},
    {PACED,120,1,0,7500,33,0,0,1920,1080,60}
};
#elif defined(LAB_PORTABLE17)
#define LAB_MEMORY_KEY "renderer"
#ifdef SP_HANGAR
#define LAB_LIGHT 3
#else
#define LAB_LIGHT 0
#endif
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard; } phases[]={
    {PACED,120,0,LAB_LIGHT,7500,33,0,0},
    {PACED,300,0,LAB_LIGHT,7500,33,0,0},
    {PACED,300,0,LAB_LIGHT,0,33,1,1},
    {PACED,300,4,LAB_LIGHT,7500,33,0,0},
    {PACED,300,4,LAB_LIGHT,0,33,1,1},
    {PACED,600,300,LAB_LIGHT,7500,33,0,0},
    {PACED,600,300,LAB_LIGHT,0,33,1,1},
    {PACED,900,0,LAB_LIGHT,0,33,1,1},
};
#elif defined(LAB_INTEGRATED16)
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,automatic,guard; } phases[]={
    {PACED,120,0,3,7500,33,0,0},
    {PACED,300,0,3,7500,33,0,0},
    {PACED,300,0,3,0,33,1,1},
    {PACED,300,4,3,7500,33,0,0},
    {PACED,300,4,3,0,33,1,1},
    {PACED,600,300,3,7500,33,0,0},
    {PACED,600,300,3,0,33,1,1},
    {PACED,900,0,3,0,33,1,1},
    {PACED,5400,300,3,0,33,1,1},
};
#elif defined(LAB_CONT52)
#include "stream52.inc"
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,target; } phases[]={
#if !defined(LAB_NATIVE56) && !defined(LAB_SOLO54)
    {PACED,60*LAB_WINDOWS52,0,3,0,33,0},
#endif
    {PACED,60*LAB_WINDOWS52,0,3,0,33,0}
};
#elif defined(LAB_AUTO51)
#include "auto51.h"
#define WINDOW(ms) {PACED,60,0,3,0,33,1000*(ms)}
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,target; } phases[]={
#ifdef LAB_RAMP51
    WINDOW(0), WINDOW(20), WINDOW(24), WINDOW(25), WINDOW(25), WINDOW(25),
    WINDOW(27), WINDOW(27), WINDOW(27), WINDOW(30), WINDOW(30), WINDOW(32),
    WINDOW(25), WINDOW(25), WINDOW(24), WINDOW(24), WINDOW(20), WINDOW(20),
    WINDOW(20), WINDOW(20), WINDOW(20), WINDOW(0)
#elif defined(LAB_BURST51)
    WINDOW(20), WINDOW(32), WINDOW(20), WINDOW(30), WINDOW(24), WINDOW(20),
    WINDOW(27), WINDOW(27), WINDOW(20), WINDOW(20), WINDOW(20), WINDOW(20),
    WINDOW(20), WINDOW(20), WINDOW(20), WINDOW(0)
#else
    WINDOW(0), WINDOW(0), WINDOW(0), WINDOW(0), WINDOW(0), WINDOW(0)
#endif
};
#undef WINDOW
#elif defined(LAB_GRAPH50) && defined(LAB_LOAD49)
#define GRAPH_LOAD(us) {DIRECT,120,0,3,0,33,us,2160}, {PACED,120,0,3,0,33,us,1440}, {PACED,120,0,3,0,33,us,1080}
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,target,height; } phases[]={
    GRAPH_LOAD(20000), GRAPH_LOAD(24000), GRAPH_LOAD(27000), GRAPH_LOAD(30000), GRAPH_LOAD(32000)
};
#undef GRAPH_LOAD
#elif defined(LAB_GRAPH50)
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,step,height; } phases[]={
#ifdef LAB_QUALITY15
#define GRAPH_CASE(h) {PACED,120,0,3,7500,33,2,h}, {PACED,120,0,3,7500,33,8,h}
#else
#define GRAPH_CASE(h) {PACED,60,0,3,7500,33,0,h}, {PACED,240,0,3,7500,33,0,h}
#endif
    GRAPH_CASE(2160), GRAPH_CASE(1440), GRAPH_CASE(1080)
#undef GRAPH_CASE
};
#elif defined(LAB_QUALITY15)
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,step; } phases[]={
    {PACED,120,0,3,7500,50,2},
    {PACED,120,0,3,7500,50,8},
    {PACED,120,0,3,7500,33,2},
    {PACED,120,0,3,7500,33,8},
    {PACED,120,0,3,7500,25,2},
    {PACED,120,0,3,7500,25,8},
};
#elif defined(LAB_LOAD49)
#define LOAD_CASE(us) {DIRECT,120,0,3,0,33,us}, {PACED,120,0,3,0,33,us}, {PACED,120,0,3,0,25,us}
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow,target; } phases[]={
    LOAD_CASE(20000), LOAD_CASE(24000), LOAD_CASE(27000), LOAD_CASE(30000), LOAD_CASE(32000)
};
#undef LOAD_CASE
#elif defined(LAB_FLOW14)
static const struct { unsigned mode,pairs,repeat,lighting,delay,flow; } phases[]={
    {PACED,60,0,3,7500,50},
    {PACED,240,0,3,7500,50},
    {PACED,240,0,3,10500,50},
    {PACED,240,4,3,7500,50},
    {PACED,300,300,3,7500,50},
    {PACED,60,0,3,7500,33},
    {PACED,240,0,3,7500,33},
    {PACED,240,0,3,10500,33},
    {PACED,240,4,3,7500,33},
    {PACED,300,300,3,7500,33},
    {PACED,60,0,3,7500,25},
    {PACED,240,0,3,7500,25},
    {PACED,240,0,3,10500,25},
    {PACED,240,4,3,7500,25},
    {PACED,300,300,3,7500,25},
    {PACED,900,0,3,10500,25},
    {PACED,240,0,3,7500,50},
};
#elif defined(LAB_RECOVERY13)
static const struct { unsigned mode,pairs,repeat,lighting,delay,automatic; } phases[]={
    {PACED,120,0,3,7500,0},
    {PACED,300,0,3,7500,0},
    {PACED,300,0,3,7500,1},
    {PACED,300,4,3,7500,0},
    {PACED,300,4,3,7500,1},
    {PACED,600,300,3,7500,0},
    {PACED,600,300,3,7500,1},
    {PACED,1200,300,3,7500,1},
};
#elif defined(LAB_GUARD12)
static const struct { unsigned mode,pairs,repeat,lighting,delay,guard; } phases[]={
    {PACED,120,0,3,7500,0},
    {PACED,480,0,3,7500,0},
    {PACED,480,0,3,0,0},
    {PACED,480,0,3,0,1},
    {PACED,240,0,1,14000,0},
    {PACED,240,0,1,0,0},
    {PACED,240,0,1,0,1},
    {PACED,480,0,4,7500,0},
    {PACED,480,0,4,0,0},
    {PACED,480,0,4,0,1},
    {PACED,240,4,3,7500,0},
    {PACED,240,4,3,0,0},
    {PACED,240,4,3,0,1},
    {PACED,1800,0,3,0,1},
};
#elif defined(LAB_ADAPTIVE11)
/* Delay zero selects feedback. Lighting 4 alternates the two RT profiles. */
static const struct { unsigned mode,pairs,repeat,lighting,delay; } phases[]={
    {PACED,120,0,3,7500},
    {PACED,480,0,3,7500},
    {PACED,480,0,3,0},
    {PACED,240,0,1,14000},
    {PACED,240,0,1,0},
    {PACED,480,0,4,7500},
    {PACED,480,0,4,0},
    {PACED,240,4,3,7500},
    {PACED,240,4,3,0},
    {PACED,1800,0,3,0},
};
#elif defined(LAB_LATENCY10)
static const struct { unsigned mode,pairs,repeat,lighting,delay; } phases[]={
    {PACED,120,0,3,7500},
    {DIRECT,240,0,3,7500},
    {PACED,240,0,3,7500},
    {PACED,240,0,3,8500},
    {PACED,240,0,3,9500},
    {PACED,240,0,3,11000},
    {PACED,240,0,1,7500},
    {PACED,240,0,1,14000},
    {PACED,240,4,3,7500},
    {PACED,240,4,1,7500},
    {PACED,240,1,1,7500},
    {PACED,240,1,1,0},
    {PACED,1800,0,1,14000},
};
#else
/* One warm-up, mirrored normal pairs, extra full renders and a sustained run. */
static const struct { unsigned mode,pairs,repeat; } phases[]={
    {PACED,120,0},
    {DIRECT,300,0},{PACED,300,0},{PACED,300,0},{DIRECT,300,0},
    {PACED,300,4},{PACED,300,2},{DIRECT,300,1},{PACED,300,1},
    {PACED,5400,0}
};
#endif
static unsigned phase;
#ifdef LAB_VARIABLE30
#include "variable.inc"
#endif
#ifndef LAB_MEMORY_KEY
#define LAB_MEMORY_KEY "hangar"
#endif

static void summary(metrics *m,const lab_session *s,unsigned n,producer *p)
{
    unsigned count=phases[phase].pairs;
    unsigned over=0;
#ifdef LAB_DEADLINE29
    /* Pair by input before any timing arrays are sorted. Exclude the
     * unscheduled first pair from wake-up and queue wait statistics. */
    static uint32_t wake[LAB_PAIRS],queue[LAB_PAIRS];
    for (unsigned i=1;i<count;i++) {
        wake[i-1]=(uint32_t)(p->produced[i+1]-p->render[i+1]-p->due[i+1]);
        queue[i-1]=m->wait[2*i];
    }
    LOG("deadline phase=%u feedback=%u wake95=%u queue05=%u prime_late=%u\n",
        phase,!phases[phase].delay,lab_percentile(wake,count-1,95),
        lab_percentile(queue,count-1,5),(m->interval[0]>25025u)+(m->interval[1]>25025u));
#endif
#ifdef LAB_QUALITY15
    const lab_quality *q=&m->quality;
    LOG("quality phase=%u step=%u frames=%u samples=%u error=%u blend=%u large=%u squared=%llu ref_sig=%08x\n",
        phase,phases[phase].step,q->frames,q->samples,q->error,q->blend,q->large,q->squared,q->signature);
    LOG("detail phase=%u edges=%u gradient=%u loss=%u moving=%u echo=%u\n",
        phase,q->edges,q->gradient,q->loss,q->moving,q->echo);
    LOG("reflection phase=%u reflected=%u reflection=%u temporal=%u variation=%u\n",
        phase,q->reflected,q->reflection,q->temporal,q->variation);
#endif
#ifdef LAB_RECOVERY13
    const lab_recovery *r=&m->recovery;
    LOG("recovery phase=%u auto=%u direct=%u entries=%u returns=%u enter=%u resume=%u real_late=%u\n",
        phase,phases[phase].automatic,m->direct_count,r->entries,r->returns,
        r->first_entry,r->first_return,m->real_late);
#endif
#ifdef LAB_ADAPTIVE11
    unsigned changes=0;
    unsigned samples=count-1;
#if defined(LAB_INTEGRATED16) && !defined(LAB_MULTI26)
    samples=m->counts[MID]-(m->recovery.direct?0:1);
#endif
    for (unsigned i=1;i<samples;i++) changes+=m->delays[i]!=m->delays[i-1];
    unsigned median=lab_percentile(m->delays,samples,50);
    LOG("pacer phase=%u samples=%u low=%u median=%u high=%u changes=%u\n",
        phase,samples,m->delays[0],median,m->delays[samples?samples-1:0],changes);
#ifdef LAB_GUARD12
    LOG("guard phase=%u enabled=%u misses=%u maximum=%u margin=%u\n",
        phase,phases[phase].guard,m->pacer.misses,m->pacer.maximum,m->pacer.margin);
#endif
#endif
#ifdef LAB_LATENCY10
    /* Pair timestamps before percentile sorting destroys frame order. */
    static uint32_t total[LAB_PAIRS];
    for (unsigned i=0;i<count;i++) {
        total[i]=p->render[i+1]+m->age[i];
        if (s->mode==PACED) m->source[i]+=p->render[i+1];
    }
    unsigned real50=lab_percentile(total,count,50);
    unsigned real95=lab_percentile(total,count,95);
    unsigned real99=lab_percentile(total,count,99);
    LOG("latency phase=%u lighting=%u delay=%u real50=%u real95=%u real99=%u first95=%u\n",
        phase,phases[phase].lighting,phases[phase].delay,real50,real95,real99,
        s->mode==PACED?lab_percentile(m->source,count,95):real95);
#endif
    for (unsigned i=1;i<=count;i++) over+=p->render[i]>33367;
    unsigned interval95=lab_percentile(m->interval,n,95);
    unsigned interval99=lab_percentile(m->interval,n,99);
    unsigned render50=lab_percentile(p->render+1,count,50);
    unsigned render95=lab_percentile(p->render+1,count,95);
    LOG("result phase=%u mode=%u real=%u mid=%u hold=%u us=%llu late=%u dt95=%u dt99=%u max=%u fallback=%u\n",
        phase,s->mode,m->counts[REAL],m->counts[MID],m->counts[HOLD],
        (unsigned long long)(m->previous-m->start),m->late,interval95,interval99,m->interval[n-1],m->fallback);
    LOG("work phase=%u render50=%u render95=%u over=%u mid95=%u age95=%u blocked=%u changed=%u distinct=%u real_sig=%08x mid_sig=%08x\n",
        phase,render50,render95,over,lab_percentile(m->mid_time,m->counts[MID],95),
        lab_percentile(m->age,count,95),p->blocked,m->changed,m->distinct,m->signature,m->mid_signature);
    LOG("resident phase=%u " LAB_MEMORY_KEY "=%llu graph=%llu\n",phase,
        (unsigned long long)viewer_bytes(0),(unsigned long long)graph_bytes());
}
