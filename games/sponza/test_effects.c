/* Host Sponza integration check. These are offscreen outputs, not PS5 timings. */
#include "effects.h"
#include "compare.h"
#include "capture.h"
#include "camera.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { W=SP_OUT_W, H=SP_OUT_H, N=W*H };
static uint32_t last[N], baseline[N];

/* The chosen Sponza views have textured edges. Check individual scanlines
 * so an omitted partial workgroup cannot hide in a whole-image average. */
static int populated(const uint32_t *p, unsigned count, unsigned step)
{
    unsigned visible=0;
    for (unsigned i=0;i<count;i++) {
        unsigned rgb=p[i*step]&0xffffff;
        visible+=rgb!=0 && rgb!=0xffffff;
    }
    return visible>count/2;
}

static int edges(const uint32_t *p)
{
    for (unsigned i=0;i<8;i++) {
        if (!populated(p+i*W,W,1) || !populated(p+(H-1-i)*W,W,1) ||
            !populated(p+i,H,W) || !populated(p+W-1-i,H,W)) {
            fprintf(stderr,"Blank edge at inset %u\n",i);
            return 0;
        }
    }
    return 1;
}

static int nearest(const uint32_t *p)
{
    for (unsigned y=0;y<H;y+=2) for (unsigned x=0;x<W;x+=2) {
        unsigned i=y*W+x;
        if (p[i]!=p[i+1] || p[i]!=p[i+W] || p[i]!=p[i+W+1]) return 0;
    }
    return 1;
}

static unsigned difference(const uint32_t *a, const uint32_t *b)
{
    unsigned n=0;
    for (int i=0;i<N;i++) n+=!!((a[i]^b[i])&0xffffff);
    return n;
}

static int inspect(unsigned mode, const char *label, const uint32_t *p)
{
    char name[64];
    snprintf(name,sizeof name,"mode%u-%s.ppm",mode,label);
    FILE *f=fopen(name,"wb");
    if (!f) return 0;
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    unsigned visible=0;
    for (unsigned i=0;i<N;i++) {
        unsigned rgb=p[i]&0xffffff;
        visible+=rgb!=0 && rgb!=0xffffff;
        putc(rgb>>16,f);
        putc((rgb>>8)&255,f);
        putc(rgb&255,f);
    }
    int ok=!ferror(f);
    return !fclose(f) && ok && visible>N/2;
}

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"%d: %s (%s)\n",__LINE__,#x,error?error:"check"); goto done; } } while (0)
int main(int argc,char **argv)
{
    const char *error=NULL;
    sp_scene s={0};
    sp_renderer *r=NULL;
    sp_effects *e=NULL;
    int result=1;
    of_fsr_radv_device d;
    REQUIRE(SP_W==1920 && SP_H==1080 && W==3840 && H==2160);
    int smoke=argc==3 && !strcmp(argv[2],"--smoke");
    REQUIRE((argc==2 || smoke) && sp_load(&s,argv[1]));
    r=sp_create(&s,W,H,&error);
    REQUIRE(r && sp_resize(r,SP_W,SP_H) && sp_device(r,&d));
    e=sp_effects_create(&d,&error);
    REQUIRE(e);
    for (unsigned mode=0;mode<4;mode++) {
        if (smoke && mode && mode!=(SP_UP|SP_FG)) continue;
        int up=!!(mode&SP_UP), fg=!!(mode&SP_FG);
        sp_camera c={0};
        float vp[16],prev[16];
        for (unsigned i=0;i<(fg && !smoke?4u:2u);i++) {
            sp_inputs in;
            const uint32_t *real,*mid;
            float jitter[2]={0};
            if (up) sp_jitter(i%2,jitter);
            if (!(i%2)) sp_pose(&c,s.cameras,i?0:2);
            else c.yaw+=.01f;
            sp_matrix(&c,vp);
            REQUIRE(sp_draw_gpu(r,vp,i%2?prev:vp,jitter[0],jitter[1],&in,&error));
            if (smoke) {
                REQUIRE(sp_effects_run_ex(e,&in,up,fg,i==0,0,up?2:0,jitter,1.f/30,
                                          tanf(c.fov*.5f),&real,&mid,&error));
            } else {
                REQUIRE(sp_effects_run(e,&in,up,fg,i==2,jitter,1.f/30,tanf(c.fov*.5f),&real,&mid,&error));
            }
            REQUIRE(real && !!mid==(fg && i%2));
            REQUIRE(edges(real));
            REQUIRE(nearest(real)==!up);
            if (mid) {
                REQUIRE(edges(mid));
                unsigned a=difference(last,mid), b=difference(real,mid);
                printf("mode %u pair %u midpoint differences %u %u\n",mode,i/2,a,b);
                REQUIRE(a>N/100 && b>N/100);
                REQUIRE(inspect(mode,i==1?"mid":"cut-mid",mid));
            }
            if (i==1) {
                REQUIRE(inspect(mode,"real",real));
                REQUIRE(difference(last,real)>N/100);
                if (!mode) memcpy(baseline,real,sizeof baseline);
                if (up) REQUIRE(difference(baseline,real)>N/100);
                if (!up) REQUIRE(!difference(baseline,real));
            }
            memcpy(last,real,sizeof last);
            memcpy(prev,vp,sizeof vp);
            printf("mode %u frame %u passed\n",mode,i);
            fflush(stdout);
        }
    }
    /* Hold the pose and reuse exactly the same sample while comparing RCAS.
     * Each level uses a fresh history so accumulation cannot mask a no-op. */
    sp_camera c={0};
    float vp[16],jitter[2]={0};
    sp_inputs in;
    const uint32_t *real,*mid;
    sp_pose(&c,s.cameras,2);
    sp_matrix(&c,vp);
    /* Repeat the same moving pair with only the resolve toggled. Real
     * endpoint pixels must be identical and the correction must be local. */
    for (unsigned corrected=0;corrected<2;corrected++) {
        sp_effects_control(e,corrected);
        for (unsigned step=0;step<2;step++) {
            sp_objects(r,1,2,.5f+step/30.f,.5f);
            sp_jitter(step,jitter);
            REQUIRE(sp_draw_gpu(r,vp,vp,jitter[0],jitter[1],&in,&error));
            REQUIRE(sp_effects_run_ex(e,&in,1,1,!step,0,2,jitter,1.f/30,
                                      tanf(c.fov*.5f),&real,&mid,&error));
            REQUIRE(real && !!mid==step);
        }
        if (!corrected) {
            memcpy(last,real,sizeof last);
            memcpy(baseline,mid,sizeof baseline);
        } else {
            unsigned changed=difference(baseline,mid);
            printf("Disocclusion changed %u midpoint pixels\n",changed);
            REQUIRE(!difference(last,real) && changed>0 && changed<N/10);
        }
    }
    sp_objects(r,0,2,0,0);
    jitter[0]=jitter[1]=0;
    REQUIRE(sp_resize(r,W,H));
    REQUIRE(sp_draw_gpu(r,vp,vp,0,0,&in,&error));
    REQUIRE(sp_effects_run_ex(e,&in,0,0,0,1,0,jitter,1.f/30,tanf(c.fov*.5f),&real,&mid,&error));
    REQUIRE(real && !mid && !nearest(real) && edges(real) && inspect(4,"native",real));
    if (smoke) {
        printf("4K smoke passed, tracked peak %llu bytes\n",(unsigned long long)sp_effects_peak(e));
        result=0;
        goto done;
    }
    memcpy(baseline,real,sizeof baseline);
    for (int native=1;native>=0;native--) {
        REQUIRE(sp_resize(r,native?W:SP_W,native?H:SP_H));
        sp_jitter(0,jitter);
        REQUIRE(sp_draw_gpu(r,vp,vp,jitter[0],jitter[1],&in,&error));
        for (unsigned level=0;level<=3;level++) {
            REQUIRE(sp_effects_run_ex(e,&in,1,!native,1,native,level,jitter,1.f/30,
                                      tanf(c.fov*.5f),&real,&mid,&error));
            REQUIRE(real && !mid && !nearest(real) && edges(real));
            unsigned changed=difference(level ? last : baseline,real);
            REQUIRE(changed>N/100);
            printf("native=%d sharpness=%u changed=%u peak=%llu\n",native,level,changed,
                   (unsigned long long)sp_effects_peak(e));
            if (!level || level==3) REQUIRE(inspect(native?5:3,level?"sharp":"reset",real));
            memcpy(last,real,sizeof last);
        }
        sp_jitter(1,jitter);
        REQUIRE(sp_draw_gpu(r,vp,vp,jitter[0],jitter[1],&in,&error));
        REQUIRE(sp_effects_run_ex(e,&in,1,!native,0,native,3,jitter,1.f/30,
                                  tanf(c.fov*.5f),&real,&mid,&error));
        REQUIRE(real && edges(real) && !!mid==!native && (!mid || edges(mid)));
    }
    sp_capture batch={0};
    sp_compare stats={.mode=SP_UP|SP_FG,.sharpness=3};
    REQUIRE(sp_begin(&batch,&stats,0));
    for (unsigned frame=0;frame<66;frame++) {
        int native=!!(stats.mode&SP_NATIVE), up=!!(stats.mode&SP_UP);
        int reset=!batch.sample;
        if (reset) REQUIRE(sp_resize(r,native?W:SP_W,native?H:SP_H));
        jitter[0]=jitter[1]=0;
        if (up) sp_jitter(batch.sample,jitter);
        REQUIRE(sp_draw_gpu(r,vp,vp,jitter[0],jitter[1],&in,&error));
        REQUIRE(sp_effects_run_ex(e,&in,up,0,reset,native,stats.sharpness,jitter,
                                  1.f/30,tanf(c.fov*.5f),&real,&mid,&error));
        REQUIRE(real && !mid);
        int status=sp_collect(&batch,&stats,real);
        REQUIRE(status>=0 && (status==2)==(frame==65));
        if (status) {
            REQUIRE(edges(real) && nearest(real)==(frame==0));
            if (frame) REQUIRE(difference(last,real)>N/100);
            memcpy(last,real,sizeof last);
        }
    }
    printf("Captured set %u\n",batch.set);
    sp_finish(&batch,&stats);
    REQUIRE(stats.mode==3 && stats.sharpness==3 && !stats.locked);
    result=0;
done:
    sp_effects_destroy(e);
    sp_destroy(r);
    sp_free(&s);
    return result;
}
