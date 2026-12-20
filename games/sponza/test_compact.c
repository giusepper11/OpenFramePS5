/* UHD playback into synthetic VideoOut backed by imported host memory.
 * The renderer and the BGRA export are test fixtures outside the FG budget. */
#define _POSIX_C_SOURCE 200112L
#include "effects.h"
#include "camera.h"
#include "compare.h"
#include "present.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s (%s)\n", \
    __LINE__,#x,error?error:"check"); goto done; } } while (0)

enum { MAX_BYTES=256u<<20, PIXELS=SP_OUT_W*SP_OUT_H };

static int export_view(const uint32_t *tiles)
{
    uint32_t row[SP_OUT_W];
    unsigned visible=0;
    for (unsigned y=0;y<SP_OUT_H;y++) {
        for (unsigned x=0;x<SP_OUT_W;x++) {
            row[x]=tiles[sp_tile_index(x,y)];
            visible+=!!(row[x]&0xffffff);
        }
        if (fwrite(row,sizeof *row,SP_OUT_W,stdout)!=SP_OUT_W) return 0;
    }
    return visible>PIXELS/2;
}

static unsigned differences(const uint32_t *a,const uint32_t *b)
{
    unsigned changed=0;
    for (unsigned y=0;y<SP_OUT_H;y++)
        for (unsigned x=0;x<SP_OUT_W;x++) {
            unsigned i=sp_tile_index(x,y);
            changed+=!!((a[i]^b[i])&0xffffff);
        }
    return changed;
}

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
    r=sp_create(&s,SP_W,SP_H,&error);
    CHECK(r && sp_import_supported(r) && sp_device(r,&device));
    sp_trial t;
    CHECK(sp_budget_trial(&device,32u<<20,&t)==0 && t.denied && !t.remaining && !t.handles);
    CHECK(sp_budget_trial(&device,MAX_BYTES,&t)==1 && !t.denied && !t.remaining && !t.handles);
    e=sp_effects_create(&device,&error);
    CHECK(e && !posix_memalign(&base,2u<<20,RADV_PRESENT_STRIDE*RADV_PRESENT_SLOTS));
    memset(base,0,RADV_PRESENT_STRIDE*RADV_PRESENT_SLOTS);
    CHECK(sp_import_display(e,base));
    sp_camera c={0};
#ifdef SP_HANGAR
    sp_pose(&c,s.cameras,0);
    sp_effects_control(e,0);
#else
    sp_pose(&c,s.cameras,2);
    sp_effects_control(e,1);
#endif
    float previous[16],initial_yaw=c.yaw;
    /* Force the pair across the ring boundary. Keep slot 1 as an
     * independent reset reference and check it after writing slot 2. */
    const unsigned first=1,mid_slot=3,real_slot=0,reset_slot=2;
    const uint32_t *reference=(uint32_t *)((char *)base+first*RADV_PRESENT_STRIDE);
    for (unsigned i=0;i<3;i++) {
        float vp[16],j[2]={0};
        sp_inputs in;
        const uint32_t *real,*mid;
        unsigned tick=i==2?0:i;
        c.yaw=initial_yaw+.008f*(tick+1);
        sp_matrix(&c,vp);
#ifdef SP_HANGAR
        hg_frame(r,c.eye,3,90+tick,90);
#else
        sp_objects(r,1,2,.5f+tick/30.f,.5f);
#endif
#ifdef SP_COMPACT_STABLE
        sp_compact_jitter(tick,j);
#endif
        CHECK(sp_draw_gpu(r,vp,tick?previous:vp,j[0],j[1],&in,&error));
        if (i==1) sp_profile_reset(e);
        sp_output(e,1,i==2?reset_slot:i?mid_slot:first,0,0,NULL);
        if (i==1) {
#ifdef SP_COMPACT_STABLE
            sp_inputs missing=in;
            missing.reactive_view=VK_NULL_HANDLE;
            CHECK(!sp_effects_run_ex(e,&missing,0,1,0,0,0,j,1.f/30,1,&real,&mid,&error));
#ifdef SP_COMPACT_PAIR
            missing=in;
            missing.front=VK_NULL_HANDLE;
            CHECK(!sp_effects_run_ex(e,&missing,0,1,0,0,0,j,1.f/30,1,&real,&mid,&error));
            CHECK(!sp_effects_run_ex(e,&in,0,1,0,0,0,j,NAN,1,&real,&mid,&error));
#ifndef SP_HANGAR
            missing=in;
            missing.layer=VK_NULL_HANDLE;
            CHECK(!sp_effects_run_ex(e,&missing,0,1,0,0,0,j,1.f/30,1,&real,&mid,&error));
#endif
#endif
#endif
            CHECK(!sp_effects_run_ex(e,&in,1,1,1,0,0,j,1.f/30,1,&real,&mid,&error));
            CHECK(!sp_effects_run_ex(e,NULL,0,1,1,0,0,j,1.f/30,1,&real,&mid,&error));
            CHECK(!real && !mid);
        }
        CHECK(sp_effects_run_ex(e,&in,0,1,i!=1,0,0,j,1.f/30,tanf(c.fov*.5f),&real,&mid,&error));
        CHECK(real && !!mid==(i==1) && sp_effects_peak(e)<=MAX_BYTES);
        CHECK(real==(uint32_t *)((char *)base+(i==2?reset_slot:i?real_slot:first)*RADV_PRESENT_STRIDE));
        if (i<2) CHECK(export_view(real));
        if (i==2) CHECK(!differences(reference,real));
        if (i==1) {
            CHECK(mid==(uint32_t *)((char *)base+mid_slot*RADV_PRESENT_STRIDE));
            CHECK(export_view(mid));
            CHECK(differences(reference,real)>10000);
            CHECK(differences(mid,real)>10000 && differences(mid,reference)>10000);
            CHECK(sp_profile_dump(e,stderr));
        }
        memcpy(previous,vp,sizeof vp);
    }
    status=0;
done:
    sp_effects_destroy(e);
    free(base);
    sp_destroy(r);
    sp_free(&s);
    return status;
}
