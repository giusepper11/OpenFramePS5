#include "adaptive.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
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
