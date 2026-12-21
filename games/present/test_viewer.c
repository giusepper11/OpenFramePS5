#include "gpu.h"
#ifdef LAB_NGP
#include "ngp.h"
#endif
#include "../display_pattern.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)
#define GPU(x) do { int rc=(x); if (rc) { fprintf(stderr,"%s: gpu.c %d\n",#x,rc); return 1; } } while (0)

int main(void)
{
    enum { STRIDE=10*1024*1024 };
    void *memory=NULL;
    CHECK(!posix_memalign(&memory,2097152,2*STRIDE));
#ifdef LAB_NGP
    struct final_surface a0={.session=1,.sequence=120},b0={.session=1,.sequence=121};
    CHECK(ngp_adjacent(&a0,&b0));
    a0.sequence=UINT32_MAX; b0.sequence=a0.sequence+1;
    CHECK(ngp_adjacent(&a0,&b0));
    b0.session++;
    CHECK(!ngp_adjacent(&a0,&b0));
    b0.session=1; a0.sequence=UINT64_MAX; b0.sequence=0;
    CHECK(!ngp_adjacent(&a0,&b0));
#endif
    GPU(gpu_open());
    GPU(gpu_attach(memory,STRIDE,2));
    for (unsigned scene=0;scene<SCENES;scene++) {
        GPU(gpu_source(scene,0));
        GPU(gpu_source(scene,1));
        lab_session s={.scene=scene,.mode=PACED,.buffers=2,.first_tag=1};
        unsigned signature=0;
#ifdef LAB_NGP
        unsigned first_mid=0;
        const unsigned frames=4;
#else
        const unsigned frames=3;
#endif
        for (unsigned i=0;i<frames;i++) {
            if (i==3) GPU(gpu_source(scene,2));
            CHECK(lab_plan(&s,1));
            lab_frame f=s.pending;
            GPU(gpu_render(&f));
            uint32_t *out=(uint32_t *)((char *)memory+f.slot*STRIDE);
            CHECK(lab_check(out,&f,scene));
#ifdef LAB_NGP
            CHECK(gpu_summary()[0]==lab_signature(out));
            CHECK((gpu_summary()[1]==7)==lab_distinct());
            CHECK(f.kind==MID ? !gpu_summary()[2] : !gpu_summary()[1]);
#endif
            const uint32_t *a=gpu_history(f.a),*b=gpu_history(f.b);
            CHECK(a && b);
            unsigned changed=0;
#ifdef LAB_NGP
            const uint32_t *mid=f.kind==MID?ngp_pixels():NULL;
            unsigned differences=0;
            CHECK(f.kind!=MID || mid);
#endif
            for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
                unsigned k=y*LAB_W+x,expected=0;
                for (unsigned shift=0;shift<32;shift+=8)
                    expected|=(((a[k]>>shift&255)+(b[k]>>shift&255))/2)<<shift;
#ifdef LAB_NGP
                if (mid) {
                    differences+=((mid[k]^expected)&0xffffffu)!=0;
                    expected=mid[k];
                }
#endif
                CHECK(out[display_tile(x,y,LAB_COLS)]==expected);
                changed+=a[k]!=b[k];
            }
            if (i==0) signature=lab_signature(out);
            if (i==1) CHECK(changed>1000);
            if (i==2) CHECK(signature!=lab_signature(out));
#ifdef LAB_NGP
            if (mid) {
                CHECK(differences>1000 && lab_signature(out)!=signature);
                printf("NGP pair %u differs from blend on %u pixels\n",f.b,differences);
                if (i==1) first_mid=lab_signature(out);
            }
#endif
            out[display_tile(120,90,LAB_COLS)]^=1;
            CHECK(!lab_check(out,&f,scene));
            CHECK(lab_confirm(&s,f.tag));
        }
#ifdef LAB_NGP
        GPU(gpu_source(scene,0));
        lab_frame replay={.kind=MID,.a=0,.b=1,.slot=0};
        CHECK(gpu_render(&replay)!=0); /* stale second slot from previous session */
        CHECK(!ngp_pixels() && ngp_complete()!=0);
        GPU(gpu_source(scene,1));
        GPU(gpu_render(&replay));
        CHECK(lab_signature(memory)==first_mid);
        printf("%s scene %u: NGP reset replay matched\n",LAB_NAME,scene);
#else
        printf("%s scene %u: two endpoints and midpoint matched every pixel\n",LAB_NAME,scene);
#endif
    }
    gpu_detach();
    gpu_close();
#ifdef LAB_NGP
    CHECK(!ngp_pixels() && ngp_complete()!=0);
#endif
    free(memory);
    return 0;
}
