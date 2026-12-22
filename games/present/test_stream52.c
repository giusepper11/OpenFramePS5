#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Synthetic completion clock and graph switch. No GPU work. */
static unsigned opened;
static int ngp_flow(unsigned h) { opened=h; return 1; }
static uint64_t sceKernelGetProcessTime(void) { static uint64_t t; return ++t; }
#define LOG(...) do { char line[256]; int n=snprintf(line,sizeof line,__VA_ARGS__); \
    assert(n>0 && (unsigned)n<sizeof line); } while (0)
#include "stream52.inc"

static void replay(unsigned lab)
{
    lab_session s={.buffers=3,.first_tag=1,.mode=PACED};
    memset(&stream52,0,sizeof stream52);
    stream52.active=opened=2160;
    assert(lab_recovery_plan(&s,0,0,0) && lab_confirm(&s,1));
    unsigned count=1;
    for (unsigned id=1;id<=60*LAB_WINDOWS52;id++) {
        unsigned direct=!stream52.active,target=lab_target52(id);
        assert(direct || opened==stream52.active);
        for (unsigned part=0;part<=!direct;part++) {
            assert(lab_recovery_plan(&s,id-1,direct,part));
            lab_frame f=s.pending;
            assert(f.b==id && f.slot==count%3 && f.tag==count+1);
            assert(f.kind==(direct || part?REAL:MID) && f.a==id-(f.kind==MID));
            assert(lab_confirm(&s,f.tag));
            ++count;
        }
        assert(observe52(lab,id,target?target:15000,direct?0:7000,33367));
        if (id%60==0) {
            const window52 *w=&stream52.windows[id/60-1];
            assert(w->elapsed==60*33367 && w->first==33367 && !w->late);
            assert(w->uhd+w->qhd+w->hd+w->direct==60);
        }
    }
    assert(s.shown==count && stream52.active==2160);
#if defined(LAB_BURST51) || defined(LAB_SOAK59)
    unsigned transition=lab==52?119:lab==61?61:62;
    assert(stream52.changes[transition].from==2160);
    assert(stream52.changes[transition].to==0);
#endif
    report52(lab);
}

int main(void)
{
    replay(52);
    replay(53);
    replay(54);
    replay(56);
    replay(57);
    replay(58);
    replay(59);
#ifdef LAB_GUARD61
    replay(61);
#endif
#ifdef LAB_SOAK59
    assert(LAB_WINDOWS52==48 && LAB_PAIRS>=2880);
    for (unsigned i=1;i<=1920;i++) assert(lab_target52(i)==lab_target52(i+960));
    assert(!lab_target52(2881));
#endif
    return 0;
}
