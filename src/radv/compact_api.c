#define VK_NO_PROTOTYPES
#include <openframe/fsr31.h>
#include <openframe/compact.h>
#include <math.h>
#ifndef SP_COMPACT_PAIR
#error "Build the Compact archive with the paired presentation profile"
#endif
#define LOCAL static
#define FAR_PLANE far_plane
#include "effects_impl.inc"

void of_compact_jitter(unsigned phase,float out[2])
{
    static const float offsets[4][2]={{-.25f,-.25f},{.25f,.25f},{.25f,-.25f},{-.25f,.25f}};
    if (out) memcpy(out,offsets[phase%4],sizeof offsets[0]);
}

int of_compact_dispatch(of_compact *e,const of_compact_frame *f,of_compact_result *out,
                        const char **error)
{
    if (out) *out=(of_compact_result){0};
    if (!error) return 0;
    *error="Compact frame";
    if (!e || !e->imported || !f || !out || f->slot>=4 ||
        !isfinite(f->jitter[0]) || !isfinite(f->jitter[1]) ||
        !isfinite(f->far_plane) || f->far_plane<=.05f ||
        !isfinite(f->delta_seconds) || f->delta_seconds<=0 ||
        !isfinite(f->tan_half_fov) || f->tan_half_fov<=0) return 0;
    const of_compact_inputs *in=&f->inputs;
    if (!in->color || !in->motion || !in->depth ||
        (f->generate && (!in->front || !in->reactive_view ||
         (f->layers && (!in->background || !in->layer))))) return 0;
    int reset=f->reset || !!f->layers!=e->correct;
    set_layers(e,f->layers);
    set_output(e,1,f->slot,f->hold,0,f->hud);
    return record_frame(e,in,0,f->generate,reset,0,0,f->jitter,f->far_plane,
                        f->delta_seconds,f->tan_half_fov,&out->real,&out->generated,error);
}
