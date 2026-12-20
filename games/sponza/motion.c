#include "motion.h"
#include <math.h>

float sp_motion_seconds(unsigned step)
{
    return ((float)step-63.f)/60.f;
}

int sp_motion_pose(sp_camera *camera, float poses[6][8], unsigned set, unsigned step)
{
    if (set<811 || set>816 || step>64) return 0;
    *camera=(sp_camera){0};
    sp_pose(camera,poses,set-811);
    const float t=sp_motion_seconds(step);
    switch (set) {
    case 811: break; /* Stationary camera, moving objects. */
    case 812: camera->yaw+=.15f*t; break;
    case 813: camera->yaw-=.6f*t; break;
    case 814:
        for (int i=0;i<3;i++) camera->eye[i]+=1.5f*t*poses[3][3+i];
        break;
    case 815:
        camera->eye[0]+=t*cosf(camera->yaw);
        camera->eye[2]+=t*sinf(camera->yaw);
        break;
    case 816: camera->yaw+=1.2f*t; break;
    }
    return 1;
}

#ifndef SP_MOTION_TEST
#include "compare.h"
#include <stdio.h>
#include <string.h>

#ifdef SP_PS5
#define DIRECTORY "/data/"
#else
#define DIRECTORY ""
#endif

int save_image(const char *name, const uint32_t *pixels)
{
    enum { bytes=SP_OUT_W*SP_OUT_H*4 };
    const uint32_t fields[]={54+bytes,0,54,40,SP_OUT_W,(uint32_t)-SP_OUT_H,
                             1u|(32u<<16),0,bytes,0,0,0,0};
    FILE *f=fopen(name,"wb");
    if (!f) return 0;
    int ok=fwrite("BM",1,2,f)==2 && fwrite(fields,1,sizeof fields,f)==sizeof fields &&
           fwrite(pixels,1,bytes,f)==bytes;
    return !fclose(f) && ok;
}

static int crop(FILE *f, const uint32_t *pixels)
{
    enum { W=640,H=360 };
    static uint32_t block[W*H];
    const uint32_t *p=pixels+((SP_OUT_H-H)/2)*SP_OUT_W+(SP_OUT_W-W)/2;
    for (int y=0;y<H;y++) memcpy(block+y*W,p+y*SP_OUT_W,W*sizeof *p);
    return fwrite(block,1,sizeof block,f)==sizeof block;
}

int sp_motion_run(sp_renderer *r, sp_effects *e, float poses[6][8],
                  unsigned set, const char **error)
{
    static const char *suffix[]={"-prev.bmp","-mid.bmp","-next.bmp","-ref.bmp","-raw.bmp",".bgra"};
    int sequence=set==811 || set==813 || set==816;
    char names[6][96];
    *error="motion set";
    if (set<811 || set>816) return 0;
    for (int i=0;i<5+sequence;i++) {
        snprintf(names[i],sizeof names[i],DIRECTORY "OpenFrame-Sponza-%03u%s",set,suffix[i]);
        FILE *existing=fopen(names[i],"rb");
        if (existing) {
            fclose(existing);
            *error=NULL;
            return 2;
        }
    }
    FILE *clip=sequence ? fopen(names[5],"wb") : NULL;
    if (sequence && !clip) { *error="motion clip open"; return -1; }
    int status=0;
    float previous[16]={0};
    *error="motion viewport";
    if (!sp_resize(r,SP_W,SP_H)) goto done;
    /* Replay the same 33 input frames starting with a history reset.
     * Only the corrected pass records a clip and native step 63. */
    for (unsigned frame=0;frame<67;frame++) {
        int control=frame<33;
        unsigned i=control ? frame : frame-33;
        if (!i) sp_effects_control(e,!control);
        int native=i==33;
        sp_camera c;
        float vp[16],jitter[2]={0};
        sp_inputs inputs;
        const uint32_t *real,*mid;
        if (native) {
            *error="motion native viewport";
            if (!sp_resize(r,SP_OUT_W,SP_OUT_H)) goto done;
        } else sp_jitter(i,jitter);
        unsigned step=native ? 63 : 2*i;
        if (!sp_motion_pose(&c,poses,set,step)) goto done;
        sp_matrix(&c,vp);
        int reset=i==0 || native;
        sp_objects(r,1,c.pose,sp_motion_seconds(step),sp_motion_seconds(reset?step:step-2));
        if (!sp_draw_gpu(r,vp,reset?vp:previous,jitter[0],jitter[1],&inputs,error) ||
            !sp_effects_run_ex(e,&inputs,!native,!native,reset,native,native?0:2,
                               jitter,1.f/30,tanf(.5f*c.fov),&real,&mid,error)) goto done;
        if (!real || !!mid==reset) { *error="motion midpoint"; goto done; }
        memcpy(previous,vp,sizeof previous);
        if (control) {
            if (i==32 && !save_image(names[4],mid)) {
                *error="motion control write";
                status=-1;
                goto done;
            }
            continue;
        }
        /* Consume mapped pixels before the next effect submission. */
        if ((clip && i>=2 && !native && (!crop(clip,mid) || !crop(clip,real))) ||
            (i==31 && !save_image(names[0],real)) ||
            (i==32 && (!save_image(names[1],mid) || !save_image(names[2],real))) ||
            (native && !save_image(names[3],real))) {
            *error="motion write";
            status=-1;
            goto done;
        }
    }
    status=1;
    *error=NULL;
done:
    sp_effects_control(e,1);
    sp_objects(r,0,0,0,0);
    if (clip && fclose(clip) && status==1) { *error="motion close"; return -1; }
    return status;
}
#endif
