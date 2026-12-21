#include "bridge.h"
#include "gpu.h"
#include "ngp.h"
#include "../display_pattern.h"
#include <stdio.h>
#include <stdlib.h>
#define VERIFY(x) do { if (!(x)) { fprintf(stderr,"bridge line %d: %s\n",__LINE__,#x); return 1; } } while (0)
int main(void)
{
    void *out=NULL;
    VERIFY(!posix_memalign(&out,2097152,2*BR_STRIDE));
    VERIFY(!gpu_open());
    VERIFY(bridge_connect()==IMPORTED);
    VERIFY(!gpu_import_history(bridge_pages(),BR_STRIDE));
    VERIFY(!gpu_attach(out,BR_STRIDE,2));
    lab_session session={.mode=PACED,.buffers=2,.first_tag=1};
    VERIFY(!gpu_source(0,0));
    for (unsigned i=0;i<5;i++) {
        VERIFY(lab_plan(&session,1));
        lab_frame f=session.pending;
        if (f.kind==MID) VERIFY(!gpu_source(0,f.b));
        VERIFY(!gpu_render(&f));
        uint32_t *pixels=(uint32_t *)((char *)out+f.slot*BR_STRIDE);
        VERIFY(lab_check(pixels,&f,0));
        VERIFY(gpu_summary()[0]==lab_signature(pixels));
        const uint32_t *linear=f.kind==MID?ngp_pixels():gpu_history(f.a);
        VERIFY(linear && (f.kind!=MID || lab_distinct()));
        for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++)
            VERIFY(linear[y*LAB_W+x]==pixels[display_tile(x,y,LAB_COLS)]);
        printf("frame=%u mid=%u signature=%08x\n",i,f.kind==MID,gpu_summary()[0]);
        VERIFY(lab_confirm(&session,f.tag));
    }
    gpu_detach();
    gpu_close();
    VERIFY(bridge_finish());
    bridge_close();
    free(out);
    return 0;
}
