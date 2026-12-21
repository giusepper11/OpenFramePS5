#include "../display_pattern.h"

/* The gated producer cannot begin the next input until the MID flip.
 * The consumer reads this sample set after publication and before release. */
static lab_sample samples15[120*67];
static unsigned step15=2;

void quality_begin(unsigned stride)
{
    step15=stride;
    memset(samples15,0,sizeof samples15);
}

static int capture15(const uint32_t *pixels,unsigned profile)
{
    if (!pixels) return 0;
    unsigned i=0;
    for (unsigned y=12;y<LAB_H;y+=16) for (unsigned x=8;x<LAB_W;x+=16) {
        lab_sample *s=&samples15[i++];
        const uint32_t *p=pixels+y*LAB_W+x;
        if (profile==1) s->shadow=p[0];
        else if (profile==3) { s->truth=p[0]; s->right=p[1]; }
        else { s->endpoint[0]=s->endpoint[1]; s->endpoint[1]=p[0]; }
    }
    return 1;
}

int quality_score(lab_quality *q,unsigned id,const uint32_t *out,unsigned signature)
{
    if (id!=q->frames+1 || id!=next_frame-1) return 0;
    unsigned hash=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        hash=(hash^out[display_tile(x,y,LAB_COLS)])*16777619u;
    if (hash!=signature) return 0;
    unsigned i=0;
    for (unsigned y=12;y<LAB_H;y+=16) for (unsigned x=8;x<LAB_W;x+=16) {
        unsigned pos=display_tile(x,y,LAB_COLS);
        lab_measure(q,&samples15[i++],out[pos],out[display_tile(x+1,y,LAB_COLS)]);
    }
    ++q->frames;
    return 1;
}
