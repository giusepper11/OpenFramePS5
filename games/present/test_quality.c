#include "fraction.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    lab_quality q={0};
    lab_sample s={.endpoint={0,0xffffff},.truth=0x808080,.right=0x404040};
    lab_measure(&q,&s,s.truth,s.right);
    assert(q.samples==1 && !q.error && !q.squared && q.blend==3);
    assert(q.edges==1 && !q.gradient && !q.loss && !q.echo && q.moving==1);
    assert(q.reflected==1 && !q.temporal);
    lab_measure(&q,&s,0,0);
    assert(q.error==384 && q.squared==49152 && q.large==1 && q.echo==1);
    assert(q.gradient==64 && q.loss==1 && q.variation==128 && q.temporal==1);
    s.shadow=s.truth;
    lab_measure(&q,&s,0xffffff,0);
    assert(q.reflected==2 && q.temporal==1 && q.reflection==384);
    fraction_stats f={0};
    assert(panel_left(1,1,3)==192 && panel_left(1,3,4)==202);
    assert(panel(160,300,160) && !panel(352,300,160) && !panel(160,780,160));
    fraction_measure(&f,1,3,0,0xffffff,0x555555,0x555555,0,1);
    assert(!f.error && !f.blend && f.covered==1 && !f.cover_error && !f.echo);
    fraction_measure(&f,3,4,0,0xffffff,0xbfbfbf,0xffffff,1,0);
    assert(f.samples==2 && f.moving==2 && f.echo==1 && f.error==192);
    assert(!f.blend && f.revealed==1 && f.reveal_error==192);
    puts("Synthetic midpoint and fractional quality checks passed");
    return 0;
}
