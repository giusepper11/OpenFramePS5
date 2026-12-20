/* Offscreen integration test with the actual Hangar and AMD inventory. */
#include "effects.h"
#include "camera.h"
#include "compare.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef SP_BUDGET
#include "test_budget.h"
#endif

#ifdef SP_PROFILE
/* Keep the normal TSV on stderr, checking that both ordered FSR passes
 * reference FG's image instead of accounting for another output allocation. */
static int profile_alias(sp_effects *e)
{
    FILE *f=tmpfile();
    if (!f) return 0;
    int ok=sp_profile_dump(e,f);
    rewind(f);
    char line[4096];
    unsigned uses=0;
    while (fgets(line,sizeof line,f)) {
        if (fputs(line,stderr)==EOF || !strchr(line,'\n')) ok=0;
        if (strstr(line,"mem_resource\tfsr\tOUTPUT\t")) ok=0;
        if (!strncmp(line,"mem_pass\t",9) && strstr(line,"fg.RESULT")) {
            if (strstr(line,"ffx_fsr3upscaler_accumulate_pass")) uses|=1;
            if (strstr(line,"ffx_fsr3upscaler_rcas_pass")) uses|=2;
        }
    }
    if (ferror(f)) ok=0;
    return !fclose(f) && ok && uses==3;
}
#endif

int main(int argc,char **argv)
{
    const char *error="device";
    sp_scene s;
    if (argc!=2 || !sp_load(&s,argv[1])) return 1;
    sp_renderer *r=sp_create(&s,SP_W,SP_H,&error);
    of_fsr_radv_device d;
    sp_effects *e=NULL;
    int result=1;
    if (!r || !sp_device(r,&d)) goto done;
#ifdef SP_BUDGET
    if (!check_budgets(&d)) goto done;
#endif
    e=sp_effects_create(&d,&error);
    if (!e) goto done;
    sp_effects_control(e,0);
    uint64_t idle=sp_effects_live(e);
    sp_camera c={0};
    sp_pose(&c,s.cameras,0);
    float previous[16];
    for (unsigned i=0;i<2;i++) {
#ifdef SP_PROFILE
        if (i) sp_profile_reset(e);
#endif
        float vp[16],j[2];
        sp_inputs inputs;
        const uint32_t *real,*mid;
        c.yaw+=.008f;
        sp_matrix(&c,vp);
        sp_jitter(i,j);
        hg_frame(r,c.eye,3,90+i,90);
        if (!sp_draw_gpu(r,vp,i?previous:vp,j[0],j[1],&inputs,&error) ||
            !sp_effects_run_ex(e,&inputs,1,1,!i,0,2,j,1.f/30,tanf(c.fov*.5f),&real,&mid,&error))
            goto done;
        error="invalid UHD output";
        /* A linear pair requires one encoded image and two staging slots. */
        if (sp_effects_live(e)<idle+12ull*SP_OUT_W*SP_OUT_H) goto done;
        if (!real || !!mid!=!!i) goto done;
        if (i) {
            unsigned changed=0,visible=0;
            for (unsigned p=0;p<SP_OUT_W*SP_OUT_H;p++) {
                changed+=!!((mid[p]^real[p])&0xffffff);
                visible+=!!(mid[p]&0xffffff);
            }
            fprintf(stderr,"UHD mid visible=%u changed=%u\n",visible,changed);
            if (visible<4000000 || changed<10000) goto done;
        }
        if (fwrite(real,4,SP_OUT_W*SP_OUT_H,stdout)!=SP_OUT_W*SP_OUT_H ||
            (mid && fwrite(mid,4,SP_OUT_W*SP_OUT_H,stdout)!=SP_OUT_W*SP_OUT_H)) goto done;
        memcpy(previous,vp,sizeof vp);
    }
#ifdef SP_PROFILE
    error="incomplete profiling data or unshared FSR output";
    if (!profile_alias(e)) goto done;
#endif
    result=0;
done:
    if (result) fprintf(stderr,"%s\n",error?error:"failed");
    if (e) sp_effects_destroy(e);
    sp_destroy(r);
    sp_free(&s);
    return result;
}
