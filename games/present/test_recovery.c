#include "profile.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    lab_session s={.first_tag=10,.buffers=3,.first_slot=2,.mode=PACED};
    lab_recovery r={0};
    assert(lab_recovery_plan(&s,0,0,0));
    assert(s.pending.kind==REAL && !s.pending.b && lab_confirm(&s,10));
    unsigned tag=11;
    for (unsigned id=1;id<=60;id++) {
        unsigned heavy=id%4==0 && id<=20;
        lab_update_recovery(&r,id,heavy || (id>=25 && id<=30)?24000:18000);
        assert(r.direct==(id>=26 && id<42));
        for (int second=0;second<=!r.direct;second++) {
            assert(lab_recovery_plan(&s,id-1,r.direct,second));
            assert(!lab_recovery_plan(&s,id-1,r.direct,second));
            lab_frame f=s.pending;
            assert(f.b==id && f.tag==tag && f.slot==(tag-10+2)%3);
            assert(f.kind==(r.direct || second?REAL:MID));
            assert(f.a==id-(f.kind==MID));
            assert(lab_confirm(&s,tag++));
        }
    }
    assert(r.entries==1 && r.returns==1 && r.first_entry==26 && r.first_return==42);
    assert(s.shown==1+120-16);
    assert(!lab_recovery_plan(&s,LAB_PAIRS,0,0));
    assert(!lab_recovery_plan(&s,60,1,1));
    lab_pacer p={0};
    r=(lab_recovery){0};
    lab_profile profile={.automatic=1,.recovery=&r,.pacer=&p};
    assert(!lab_profile_source(&profile,2,16000));
    assert(!lab_profile_mid(&profile,1,7100,0,0));
    unsigned mids=0;
    for (unsigned id=1;id<=5400;id++) {
        unsigned tick=id%300;
        unsigned render=tick>=61 && tick<=180?32000:16000;
        assert(lab_profile_source(&profile,id,render));
        assert(!lab_profile_source(&profile,id,render));
        assert(r.direct==(tick>=62 && tick<192));
        if (r.direct) {
            assert(!lab_profile_mid(&profile,id,7100,0,0));
            continue;
        }
        if (tick==192) assert(!p.delay && !p.margin && !p.cursor);
        assert(!lab_profile_source(&profile,id+1,render));
        assert(!lab_profile_mid(&profile,id+1,7100,0,0));
        unsigned delay=lab_profile_mid(&profile,id,7100,16683,
                                        tick==61 || tick==192?33366:16683);
        assert(delay>=7000 && delay<=16000);
        if (tick==192) assert(delay==7500);
        ++mids;
    }
    assert(mids==3060 && r.entries==18 && r.returns==18);
    assert(p.misses==18 && p.maximum==500);
    puts("Synthetic recovery checks passed");
    return 0;
}
