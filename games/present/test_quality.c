#include "quality.h"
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
    puts("Synthetic midpoint quality checks passed");
    return 0;
}
