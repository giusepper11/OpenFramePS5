#define VK_NO_PROTOTYPES
#include "effects.h"
#include "camera.h"
#include "compare.h"
#ifdef SP_EMBEDDED
#include "embedded.inc"
#elif !defined(SP_COMPACT_PAIR)
/* Preserve the original full-profile ABI. */
#define of_compact sp_effects
#define of_compact_inputs sp_inputs
#define of_compact_trial sp_trial
#define set_output sp_output
#define set_layers sp_effects_control
#define record_frame sp_effects_run_ex
#define of_compact_profile_reset sp_profile_reset
#define of_compact_profile_dump sp_profile_dump
#define of_compact_live sp_effects_live
#define of_compact_peak sp_effects_peak
#define of_compact_us sp_effects_us
#define of_compact_destroy sp_effects_destroy
#define of_compact_create sp_effects_create
#define of_compact_import_display sp_import_display
#define of_compact_budget_trial sp_budget_trial
#define LOCAL
#define FAR_PLANE SP_FAR
#include "../../src/radv/effects_impl.inc"
#else
#include <stdlib.h>
struct sp_effects {
    of_compact *ctx;
    of_compact_frame frame;
    struct radv_hud hud;
    int direct;
};

sp_effects *sp_effects_create(const of_fsr_radv_device *d,const char **error)
{
    if (!error) return NULL;
    *error="Compact adapter";
    sp_effects *e=calloc(1,sizeof *e);
    if (!e) return NULL;
    e->ctx=of_compact_create(d,error);
    if (!e->ctx) { free(e); return NULL; }
    e->frame.layers=1;
    e->frame.far_plane=SP_FAR;
    return e;
}

void sp_effects_destroy(sp_effects *e)
{
    if (e) of_compact_destroy(e->ctx);
    free(e);
}

void sp_output(sp_effects *e,int direct,unsigned slot,int hold,int probe,const struct radv_hud *hud)
{
    e->direct=direct && !probe;
    e->frame.slot=slot%4;
    e->frame.hold=hold;
    if (hud) e->hud=*hud;
    e->frame.hud=hud?&e->hud:NULL;
}

int sp_effects_run_ex(sp_effects *e,const sp_inputs *in,int fsr,int fg,int reset,
                      int native,unsigned sharpness,const float jitter[2],float dt,float fov,
                      const uint32_t **real,const uint32_t **mid,const char **error)
{
    *real=*mid=NULL;
    *error="Compact adapter inputs";
    if (!e || !in || !jitter || !e->direct || fsr || native || sharpness>3) return 0;
    of_compact_frame *f=&e->frame;
    f->inputs=*in;
    f->generate=fg;
    f->reset=reset;
    f->jitter[0]=jitter[0];
    f->jitter[1]=jitter[1];
    f->delta_seconds=dt;
    f->tan_half_fov=fov;
    of_compact_result out;
    if (!of_compact_dispatch(e->ctx,f,&out,error)) return 0;
    *real=out.real;
    *mid=out.generated;
    return 1;
}

int sp_effects_run(sp_effects *e,const sp_inputs *in,int fsr,int fg,int reset,
                   const float jitter[2],float dt,float fov,
                   const uint32_t **real,const uint32_t **mid,const char **error)
{
    return sp_effects_run_ex(e,in,fsr,fg,reset,0,0,jitter,dt,fov,real,mid,error);
}

void sp_effects_control(sp_effects *e,int enable) { e->frame.layers=!!enable; }
int sp_import_display(sp_effects *e,void *base) { return e && of_compact_import_display(e->ctx,base); }
uint64_t sp_effects_live(const sp_effects *e) { return e?of_compact_live(e->ctx):0; }
uint64_t sp_effects_peak(const sp_effects *e) { return e?of_compact_peak(e->ctx):0; }
int sp_effects_us(const sp_effects *e,unsigned *a,unsigned *b,unsigned *c)
{ return e && of_compact_us(e->ctx,a,b,c); }
#ifdef SP_PROFILE
void sp_profile_reset(sp_effects *e) { of_compact_profile_reset(e->ctx); }
int sp_profile_dump(sp_effects *e,FILE *f) { return of_compact_profile_dump(e->ctx,f); }
#endif
#ifdef SP_BUDGET
int sp_budget_trial(const of_fsr_radv_device *d,uint64_t limit,sp_trial *trial)
{ return of_compact_budget_trial(d,limit,trial); }
#endif
#endif
