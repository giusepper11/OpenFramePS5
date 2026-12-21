#include "../display_pattern.h"

/* One gated pair. All reference renders finish before publishing B.
 * The producer cannot overwrite this grid until the final added flip. */
enum { GRID27=240*67 };
static uint32_t samples27[5][GRID27];
static unsigned factor27=2,step27=12;

int fraction_begin(unsigned factor,unsigned step)
{
    if (factor<2 || factor>4 || (step!=12 && step!=48)) return 0;
    factor27=factor;
    step27=step;
    return 1;
}

static int capture27(unsigned id,unsigned part)
{
    unsigned base=id?id-1:0;
    unsigned left=panel_left(base,part,factor27);
    viewer_tick27(base*step27+part*step27/factor27);
    int rc=orbit_source(ORBIT,id);
    if (rc) return rc;
    uint32_t *pixels=orbit_history(id);
    if (!pixels) return __LINE__;
    for (unsigned y=300;y<780;y++) for (unsigned x=left;x<left+192;x++)
        pixels[y*LAB_W+x]=0xffe05028u;
    __asm__ volatile("mfence" ::: "memory");
    unsigned i=0;
    for (unsigned y=12;y<LAB_H;y+=16) for (unsigned x=4;x<LAB_W;x+=8)
        samples27[part][i++]=pixels[y*LAB_W+x];
    return 0;
}

int fraction_score(fraction_stats *q,unsigned id,unsigned part,const uint32_t *out,unsigned sig)
{
    if (!id || id!=q->frames+1 || id!=next_frame-1 || !part || part>=factor27) return 0;
    unsigned hash=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        hash=(hash^out[display_tile(x,y,LAB_COLS)])*16777619u;
    if (hash!=sig) return 0;
    unsigned old=panel_left(id-1,0,factor27),left=panel_left(id-1,part,factor27);
    unsigned i=0;
    for (unsigned y=12;y<LAB_H;y+=16) for (unsigned x=4;x<LAB_W;x+=8) {
        fraction_measure(q,part,factor27,samples27[0][i],samples27[factor27][i],
            samples27[part][i],out[display_tile(x,y,LAB_COLS)],panel(x,y,old),panel(x,y,left));
        ++i;
    }
    ++q->frames;
    return 1;
}
