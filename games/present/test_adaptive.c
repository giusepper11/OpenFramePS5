#include "adaptive.h"
#include "deadline.h"
#include "variable.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    assert(lab_deadline_offset(0,0,0,0)==16000);
    assert(!lab_deadline_offset(7499,5000,0,0));
    assert(!lab_deadline_offset(20001,5000,0,0));
    unsigned offset=16000;
    for (unsigned i=0;i<9;i++) offset=lab_deadline_offset(offset,4000,16683,16683);
    assert(offset==20000);
    assert(lab_deadline_offset(offset,2999,16683,16683)==18500);
    assert(lab_deadline_offset(18500,3000,16683,16683)==18500);
    assert(lab_deadline_offset(18500,3999,16683,16683)==18500);
    assert(lab_deadline_offset(offset,18000,25026,16683)==18500);
    assert(lab_deadline_offset(8000,18000,16683,33366)==7500);
    assert(lab_deadline_offset(7500,0,0,0)==7500);
    assert(!rate_target(0) && !rate_due(RATE_TOTAL+1,1,1));
    assert(rate_target(60)==30 && rate_target(61)==25 && rate_target(121)==30);
    assert(rate_target(181)==20 && rate_target(301)==15 && rate_target(420)==30);
    for (unsigned w=0;w<RATE_WINDOWS;w++) {
        unsigned first=w*RATE_PAIRS+1,fps=rate_target(first);
        uint64_t due=5000000000ull,start=due;
        for (unsigned j=0;j<RATE_PAIRS;j++) due=rate_due(first+j,due,1234);
        if (fps==30) assert(due==1234);
        else assert(due-start==RATE_PAIRS*1001000u/fps);
    }
    assert(!rate_reset(0,50000) && !rate_reset(100,99));
    assert(!rate_reset(1,37000) && rate_reset(1,37001));
    assert(!rate_space(0,70000) && !rate_space(50,49));
    assert(!rate_space(1,58400) && rate_space(1,58401));
    assert(rate_ticks(25025)==1 && rate_ticks(25026)==2);
    assert(rate_ticks(41709)==3 && rate_ticks(58393)==4);
    lab_pacer p={0};
    assert(lab_next_delay(&p,6000,8200)==7500);
    for (unsigned i=1;i<=17;i++)
        assert(lab_next_delay(&p,6000,8200)==7500+i*500);
    assert(lab_next_delay(&p,6000,8200)==16000);
    assert(lab_next_delay(&p,16900,8200)==7500);
    for (unsigned i=0;i<7;i++) assert(lab_next_delay(&p,6000,8200)==7500);
    assert(lab_next_delay(&p,6000,8200)==8000);
    assert(lab_next_delay(&p,6000,19000)==7600);
    assert(lab_next_delay(&p,UINT_MAX,UINT_MAX)==7000);
    p=(lab_pacer){0};
    assert(lab_next_delay(&p,32000,8200)==7000);
    p=(lab_pacer){0};
    assert(lab_guarded_delay(&p,14000,8200,1)==7500 && !p.misses);
    assert(lab_guarded_delay(&p,14000,8200,0)==7700);
    assert(lab_guarded_delay(&p,14000,8200,1)==7000 && p.margin==500);
    for (unsigned i=0;i<59;i++) assert(lab_guarded_delay(&p,14000,8200,0)==7200);
    assert(lab_guarded_delay(&p,14000,8200,0)==7325 && p.margin==375);
    for (unsigned i=0;i<4;i++) assert(lab_guarded_delay(&p,6000,8200,1)==7000);
    assert(p.misses==5 && p.maximum==1500 && p.margin==1500);
    for (unsigned i=0;i<24;i++) lab_guarded_delay(&p,6000,8200,0);
    assert(p.delay==14500);
    for (unsigned i=24;i<720;i++) lab_guarded_delay(&p,6000,8200,0);
    assert(!p.margin && p.delay==16000);
    assert(lab_guarded_delay(&p,UINT_MAX,UINT_MAX,0)==7000);
    puts("Synthetic adaptive timing checks passed");
    return 0;
}
