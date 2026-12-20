/* Offscreen Sponza with synthetic VideoOut slots. Compare like-for-like
 * BGRA outputs exactly, including the generated midpoint after a toggle. */
#define _POSIX_C_SOURCE 200112L
#include "effects.h"
#include "camera.h"
#include "compare.h"
#include "present.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef SP_BUDGET
#include "test_budget.h"
#endif

enum { PIXELS=SP_OUT_W*SP_OUT_H };
static uint32_t reference[2][PIXELS];

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s (%s)\n", \
    __LINE__,#x,error?error:"check"); goto done; } } while (0)

int main(int argc,char **argv)
{
    sp_scene s={0};
    sp_renderer *r=NULL;
    sp_effects *e=NULL;
    of_fsr_radv_device device;
    const char *error=NULL;
    void *base=NULL;
    int status=1;
    CHECK(argc==2 && sp_load(&s,argv[1]));
#ifdef SP_FP16
    r=sp_create(&s,SP_OUT_W,SP_OUT_H,&error);
    CHECK(r && sp_resize(r,SP_W,SP_H));
#else
    r=sp_create(&s,SP_W,SP_H,&error);
#endif
    CHECK(r && sp_import_supported(r) && sp_device(r,&device));
#ifdef SP_BUDGET
    CHECK(check_budgets(&device));
#endif
    e=sp_effects_create(&device,&error);
    CHECK(e && !posix_memalign(&base,2u<<20,RADV_PRESENT_STRIDE*RADV_PRESENT_SLOTS));
    CHECK(sp_import_display(e,base));
    uint64_t idle=sp_effects_live(e),layers=0,readback=0;
    sp_camera c={0};
    float vp[16];
    sp_pose(&c,s.cameras,2);
    sp_matrix(&c,vp);
    /* First pair always corrected, probe mode also produces linear output.
     * Second pair starts without layers, enables them on the moving frame
     * and reads back only that frame. Final direct draw retires both pools. */
    for (unsigned i=0;i<5;i++) {
        unsigned step=i%2;
        int corrected=i<2 || i==3;
        sp_effects_control(e,corrected);
        sp_output(e,i!=3,0,0,i==1,NULL);
        float j[2];
        sp_inputs in;
        const uint32_t *real,*mid;
        sp_objects(r,1,2,.5f+step/30.f,.5f);
        sp_jitter(step,j);
        CHECK(sp_draw_gpu(r,vp,vp,j[0],j[1],&in,&error));
        CHECK(sp_effects_run_ex(e,&in,1,1,!step,0,2,j,1.f/30,tanf(c.fov*.5f),
                                &real,&mid,&error));
        CHECK(real && !!mid==step);
        uint64_t live=sp_effects_live(e);
        if (!i) {
            CHECK(live>=idle+12ull*SP_W*SP_H);
            layers=live-idle;
        } else if (i==1) {
            CHECK(live>=idle+layers+12ull*PIXELS);
            readback=live-idle-layers;
            CHECK(!sp_scanout_errors(base,mid));
            CHECK(!sp_scanout_errors((uint32_t *)((char *)base+RADV_PRESENT_STRIDE),real));
            CHECK(memcmp(real,mid,sizeof reference[0]));
            memcpy(reference[0],real,sizeof reference[0]);
            memcpy(reference[1],mid,sizeof reference[1]);
        } else if (i==3) {
            CHECK(live==idle+layers+readback);
            CHECK(!memcmp(reference[0],real,sizeof reference[0]));
            CHECK(!memcmp(reference[1],mid,sizeof reference[1]));
        } else {
            CHECK(live==idle && real==base);
        }
    }
    CHECK(sp_effects_peak(e)>=idle+layers+readback);
#ifdef SP_FP16
    /* The native bypass needs a format-converting blit. Also exercise the
     * unsharpened FSR copy, which has matching half-float endpoints. */
    for (int native=1;native>=0;native--) {
        const uint32_t *real,*mid;
        float j[2]={0};
        sp_inputs in;
        CHECK(sp_resize(r,native?SP_OUT_W:SP_W,native?SP_OUT_H:SP_H));
        CHECK(sp_draw_gpu(r,vp,vp,0,0,&in,&error));
        sp_output(e,1,0,0,1,NULL);
        CHECK(sp_effects_run_ex(e,&in,!native,0,1,native,0,j,1.f/30,tanf(c.fov*.5f),
                                &real,&mid,&error));
        CHECK(real && !mid && !sp_scanout_errors(base,real));
        unsigned visible=0;
        for (unsigned k=0;k<PIXELS;k++) visible+=!!(real[k]&0xffffff);
        CHECK(visible>PIXELS/2);
    }
#endif
    printf("UHD pair identical after toggle, retired %llu layer and %llu readback bytes\n",
           (unsigned long long)layers,(unsigned long long)readback);
    status=0;
done:
    sp_effects_destroy(e);
    free(base);
    sp_destroy(r);
    sp_free(&s);
    return status;
}
