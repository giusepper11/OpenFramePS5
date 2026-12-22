#include <assert.h>

#include "auto61.h"

int main(void)
{
    lab_auto61 guard={0};
    lab_auto54 policy={0},baseline={0};

    for (unsigned i=0;i<120;++i) {
        unsigned render=i<60?20000:27000;
        assert(lab_auto61_update(&guard,&policy,render,0)==lab_auto54_update(&baseline,render,0));
    }
    assert(policy.level==2);
    assert(lab_auto61_update(&guard,&policy,30500,0)==1080);
    for (unsigned i=0;i<4;++i)
        assert(lab_auto61_update(&guard,&policy,27000,0)==1080);
    assert(lab_auto61_update(&guard,&policy,30500,0)==1080);
    assert(lab_auto61_update(&guard,&policy,30500,0)==0);
    assert(policy.level==3 && policy.stable_pairs==0);
    assert(lab_prime61_offset(30499,0)==0);
    assert(lab_prime61_offset(30500,0)==27000);

    for (unsigned i=0;i<89;++i) {
        assert(lab_auto61_update(&guard,&policy,25000,0)==0);
        assert(lab_prime61_offset(25000,policy.stable_pairs)==(i>=83?7000u:0u));
    }
    assert(lab_auto61_update(&guard,&policy,32000,0)==0);
    assert(policy.stable_pairs==0);
    for (unsigned i=0;i<89;++i)
        assert(lab_auto61_update(&guard,&policy,25000,0)==0);
    assert(lab_auto61_update(&guard,&policy,25000,0)==1080);
    return 0;
}
