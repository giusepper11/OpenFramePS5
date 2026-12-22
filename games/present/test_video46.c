#include "video46.h"
#include <assert.h>
#include <math.h>

static uint32_t data[VIDEO46_WORDS+1];
int main(void)
{
    static const double nits[]={0,1,10,100,203};
    assert(sizeof data<=32u*1024*1024);
    data[VIDEO46_WORDS]=42;
    for (unsigned slot=0;slot<2;slot++) {
        video46_fill(data,slot);
        for (unsigned tile=0;tile<510;tile++) {
            unsigned band=(tile%30)/6;
            double l=nits[slot?4-band:band]/10000.;
            double p=pow(l,2610./16384);
            unsigned v=(unsigned)round(1023*pow((3424+2413*32*p)/(4096+2392*32*p),2523./32));
            for (unsigned i=0;i<16384;i++)
                assert(data[tile*16384+i]==(0xc0000000u+v*1049601u));
        }
        assert(data[VIDEO46_WORDS]==42);
    }
    return 0;
}
