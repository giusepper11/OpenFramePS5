#include "gpu.h"
#include "producer.h"
#include "handoff.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
#define GPU(call) do { int rc=(call); if (rc) { fprintf(stderr,"gpu.c line %d\n",rc); exit(1); } } while (0)

int main(void)
{
    enum { STRIDE=10*1024*1024 };
    void *base=NULL;
    REQUIRE(!posix_memalign(&base,2097152,4*STRIDE));
    GPU(gpu_open());
    for (unsigned n=2;n<=4;n++) for (unsigned scene=0;scene<SCENES;scene++)
    for (unsigned mode=0;mode<MODES;mode++) {
        GPU(gpu_attach(base,STRIDE,n));
        producer p={.scene=scene};
        REQUIRE(producer_start(&p));
        REQUIRE(producer_wait(&p,0) && producer_wait(&p,1));
        struct timespec delay={.tv_nsec=80000000};
        nanosleep(&delay,NULL);
        lab_session s={.buffers=n,.first_tag=1,.scene=scene,.mode=mode};
        handoff h;
        REQUIRE(handoff_init(&h,n));
        for (unsigned i=0;i<=6;i++) {
            REQUIRE(lab_plan(&s,i>4));
            lab_frame f=s.pending;
            REQUIRE(producer_wait(&p,f.a) && producer_wait(&p,f.b));
            REQUIRE(handoff_begin(&h,f.slot));
            GPU(gpu_render(&f));
            REQUIRE(handoff_gpu_complete(&h,f.slot));
            uint32_t *out=(uint32_t *)((char *)base+STRIDE*f.slot);
            REQUIRE(lab_check(out,&f,scene));
            uint32_t *a=gpu_history(f.a), *b=gpu_history(f.kind==MID?f.b:f.a);
            REQUIRE(a && b);
            unsigned changes=0;
            for (unsigned k=0;k<LAB_WORDS;k++) {
                uint32_t expected=0;
                for (unsigned shift=0;shift<32;shift+=8)
                    expected|=(((a[k]>>shift&255)+(b[k]>>shift&255))/2)<<shift;
                REQUIRE(out[k]==expected);
                changes+=a[k]!=b[k];
            }
            if (f.kind==MID) REQUIRE(changes>10000);
            if (mode==DIRECT || f.kind!=REAL) producer_release(&p,f.a);
            /* Host test simulates confirmation; it has no scanout. */
            REQUIRE(handoff_queue(&h,f.slot,f.tag));
            REQUIRE(handoff_confirm(&h,f.tag));
            REQUIRE(lab_confirm(&s,f.tag));
        }
        REQUIRE(producer_stop(&p) && p.blocked);
        gpu_detach();
    }
    gpu_close();
    free(base);
    puts("Vulkan blend, history ownership and cancellation passed");
}
