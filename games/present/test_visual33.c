#include "visual33.h"
#include <assert.h>
#include <stddef.h>

int main(void)
{
    visual33_stats s={0};
    uint32_t ref[1921]={0x202020,0x404040};
    visual33_sample(&s,1,36,36,0,0,0x181818,NULL);
    visual33_sample(&s,1,36,36,0,0,0x191919,NULL);
    visual33_sample(&s,1,36,36,0,0x040404,0,NULL);
    assert(s.regions[V33_STILL].samples==2 && s.regions[V33_STILL].large==1);
    assert(s.regions[V33_BARS].error==147);
    visual33_sample(&s,1,36,884,0,0x808080,0x202020,ref);
    assert(s.regions[V33_ALL].samples==1 && !s.regions[V33_ALL].error);
    assert(s.regions[V33_MOTION].blend==96 && s.regions[V33_EDGE].blend_large==1);
    assert(s.regions[V33_MAP].samples==1);
    visual33_sample(&s,0,36,884,0,0,0,ref);
    assert(s.regions[V33_MAP].samples==1 && s.regions[V33_MOTION].samples==1);
    return 0;
}
