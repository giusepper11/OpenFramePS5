#include "recovery.h"
#include "auto51.h"
#include "auto53.h"
#include "auto54.h"
#ifdef LAB_GUARD61
#include "auto61.h"
#endif
#include "load52.h"
#if defined(LAB_GUARD61)
#define STREAM_LAB (61u)
#elif defined(LAB_LONG59)
#define STREAM_LAB (59u)
#elif defined(LAB_OVERLAP58)
#define STREAM_LAB (58u)
#elif defined(LAB_BATCH57)
#define STREAM_LAB (57u)
#elif defined(LAB_NATIVE56)
#define STREAM_LAB (56u)
#elif defined(LAB_SOLO54)
#define STREAM_LAB (54u)
#elif defined(LAB_RECOVER54)
#define STREAM_LAB (53u+phase)
#else
#define STREAM_LAB (52u+phase)
#endif

/* Defer logging until the producer is joined. Windows are reporting bins,
 * never producer or presentation sessions. */
typedef struct {
    unsigned start,end,uhd,qhd,hd,direct,elapsed,late,first,max,render95,mid95;
} window52;
static struct {
    lab_auto51 slow;
    lab_auto53 fast;
    lab_auto54 recovery;
#ifdef LAB_GUARD61
    lab_auto61 guard;
#endif
    unsigned active,render[60],mid[60],generated;
    window52 windows[LAB_WINDOWS52];
    struct { unsigned from,to,setup; } changes[60*LAB_WINDOWS52];
} stream52;

static int observe52(unsigned lab,unsigned id,unsigned render,unsigned mid,unsigned dt)
{
    unsigned k=(id-1)%60,active=stream52.active,next=active;
    window52 *w=&stream52.windows[(id-1)/60];
    if (!k) { w->first=dt; w->start=active; stream52.generated=0; }
    w->elapsed+=dt;
    if (dt>w->max) w->max=dt;
    w->late+=dt>41708;
    if (active==2160) ++w->uhd;
    else if (active==1440) ++w->qhd;
    else if (active==1080) ++w->hd;
    else ++w->direct;
    stream52.render[k]=render;
    if (active) stream52.mid[stream52.generated++]=mid;
    if (lab==53) next=lab_auto53_update(&stream52.fast,render,dt>41708);
#ifdef LAB_GUARD61
    if (lab==61) next=lab_auto61_update(&stream52.guard,&stream52.recovery,render,dt>41708);
    else
#endif
    if (lab>=54) next=lab_auto54_update(&stream52.recovery,render,dt>41708);
    if (k==59) {
        w->render95=lab_percentile(stream52.render,60,95);
        w->mid95=lab_percentile(stream52.mid,stream52.generated,95);
        if (lab==52) next=lab_auto51_update(&stream52.slow,w->render95,w->late,60);
    }
    if (next!=active) {
        uint64_t begin=sceKernelGetProcessTime();
        if (id<60*LAB_WINDOWS52 && next && !ngp_flow(next)) return 0;
        stream52.changes[id-1].from=active;
        stream52.changes[id-1].to=next;
        stream52.changes[id-1].setup=(unsigned)(sceKernelGetProcessTime()-begin);
        stream52.active=next;
    }
    w->end=next;
    return 1;
}

static void report52(unsigned lab)
{
    for (unsigned i=0;i<LAB_WINDOWS52;i++) {
        const window52 *w=stream52.windows+i;
        LOG("stream lab=%u window=%u target=%u start=%u end=%u uhd=%u qhd=%u hd=%u direct=%u us=%u late=%u first=%u max=%u render95=%u mid95=%u\n",
            lab,i,lab_target52(i*60+1),w->start,w->end,w->uhd,w->qhd,w->hd,w->direct,
            w->elapsed,w->late,w->first,w->max,w->render95,w->mid95);
        for (unsigned j=i*60;j<(i+1)*60;j++)
            if (stream52.changes[j].from!=stream52.changes[j].to)
                LOG("change lab=%u pair=%u from=%u to=%u setup=%u\n",lab,j+1,
                    stream52.changes[j].from,stream52.changes[j].to,stream52.changes[j].setup);
    }
}
