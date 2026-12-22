#define _POSIX_C_SOURCE 200809L
#include "gpu.h"
#include "ngp.h"
#include "../display_pattern.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)
enum { STRIDE=32*1024*1024 };

static int patches(const uint32_t *p)
{
    static const int codes[]={0,307,520,594,769,594,594,594};
    for (unsigned i=0;i<8;i++) {
        uint32_t word=p[display_tile(240+480*i,100,30)];
        for (unsigned c=0;c<3;c++) {
            int expected=i<5 || i==7-c?codes[i]:0;
            int actual=(word>>(10*c))&1023;
            if (abs(actual-expected)>2) {
                fprintf(stderr,"patch %u lane %u got %d expected %d\n",i,c,actual,expected);
                return 0;
            }
        }
    }
    return 1;
}

int main(void)
{
    void *slots=NULL;
    CHECK(!posix_memalign(&slots,2097152,2*STRIDE));
    CHECK(!gpu_open() && !gpu_attach(slots,STRIDE,2));
    uint64_t m[4];
    gpu_memory63(m);
    printf("Host Vulkan bytes graph=%llu history=%llu auxiliary_with_readback=%llu readback=%llu peak=%llu video=%u\n",
        (unsigned long long)m[0],(unsigned long long)m[1],(unsigned long long)m[2],
        (unsigned long long)ngp_readback63(),(unsigned long long)m[3],2*STRIDE);
    CHECK(m[0] && m[1]>=2*3840*2160*4 && m[2]>ngp_readback63() && m[3]==m[0]+m[1]+m[2]);
    CHECK(!gpu_source(ORBIT,0));
    for (unsigned i=0;i<2;i++) {
        const lab_frame real={1,0,i,i,REAL},mid={2,1,i,i+1,MID};
        int real_rc=gpu_render(&real);
        fprintf(stderr,"real status=%d signature=%x flags=%u bad=%u\n",real_rc,gpu_summary()[0],gpu_summary()[1],gpu_summary()[2]);
        CHECK(!real_rc && !gpu_summary()[1] && !gpu_summary()[2]);
        CHECK(patches(slots));
        CHECK(!gpu_source(ORBIT,i+1));
        int rc=gpu_render(&mid);
        if (rc) fprintf(stderr,"render error %d\n",rc);
        CHECK(!rc && !gpu_summary()[2] && gpu_summary()[1]==6);
        const uint32_t *linear=ngp_pixels(),*tiled=(const uint32_t *)((char *)slots+STRIDE);
        CHECK(linear && patches(tiled));
        for (unsigned y=0;y<2160;y++) for (unsigned x=0;x<3840;x++) {
            uint32_t word=linear[y*3840+x];
            CHECK((word>>30)==3 && word==tiled[display_tile(x,y,30)]);
        }
    }
    gpu_detach();
    gpu_close();
    free(slots);
    puts("PASS synthetic UHD PQ Vulkan Flow 33");
    return 0;
}
