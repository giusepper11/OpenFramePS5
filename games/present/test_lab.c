#include "lab.h"
#include "handoff.h"
#include "../display_pattern.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)

static uint32_t pixels[LAB_WORDS];

int main(void)
{
    handoff h;
    CHECK(!handoff_init(&h,1) && handoff_init(&h,2));
    CHECK(handoff_begin(&h,0) && !handoff_begin(&h,0));
    CHECK(!handoff_queue(&h,0,1) && handoff_gpu_complete(&h,0));
    CHECK(handoff_queue(&h,0,1) && !handoff_confirm(&h,2));
    CHECK(!handoff_begin(&h,0) && handoff_confirm(&h,1));
    CHECK(!handoff_begin(&h,0) && handoff_begin(&h,1));
    CHECK(handoff_gpu_complete(&h,1) && !handoff_queue(&h,1,1));
    CHECK(handoff_queue(&h,1,2) && !handoff_begin(&h,0));
    CHECK(handoff_confirm(&h,2) && handoff_begin(&h,0));
    CHECK(lab_deadline(0)==0 && lab_deadline(1)==33366 && lab_deadline(240)==8008000);
    for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
        unsigned p=display_tile(x,y,LAB_COLS);
        CHECK(p<LAB_WORDS && !pixels[p]);
        pixels[p]=1;
    }
    for (unsigned n=2;n<=4;n++) for (unsigned scene=0;scene<SCENES;scene++)
    for (unsigned mode=0;mode<MODES;mode++) {
        lab_session s={.buffers=n,.first_tag=1,.first_slot=n-1,.scene=scene,.mode=mode};
        unsigned total=mode==DIRECT?LAB_PAIRS:LAB_SAMPLES;
        for (unsigned i=0;i<=total;i++) {
            CHECK(lab_plan(&s,i>4));
            lab_frame f=s.pending;
            CHECK(f.slot==(n-1+i)%n && f.tag==s.first_tag+i);
            CHECK(f.a==(mode==DIRECT?i:i/2) && f.b==(mode==DIRECT?i:(i+1)/2));
            CHECK(f.kind==(mode==DIRECT || !(i&1)?REAL:i<=4?HOLD:MID));
            CHECK(!lab_plan(&s,0) && !lab_confirm(&s,f.tag+1));
            CHECK(s.shown==i && s.pending.tag==f.tag);
            if (i<=5) {
                uint32_t marker=(scene==ORBIT?0xff290000u:0xff530000u) |
                    ((f.kind==MID?127u:(f.a%2)*255u)<<8) | (f.a*2+(f.kind==MID));
                pixels[display_tile(0,0,LAB_COLS)]=marker;
                pixels[display_tile(960,0,LAB_COLS)]=marker;
                pixels[display_tile(1919,1079,LAB_COLS)]=marker;
                lab_overlay(pixels,&s);
                CHECK(lab_check(pixels,&f,scene));
                CHECK(!lab_check(pixels,&f,1-scene));
                pixels[display_tile(960,0,LAB_COLS)]^=1;
                CHECK(!lab_check(pixels,&f,scene));
            }
            CHECK(lab_confirm(&s,f.tag) && !lab_confirm(&s,f.tag));
        }
        CHECK(!lab_plan(&s,1));
    }
    lab_session pair={.buffers=2,.first_tag=1,.mode=PACED};
    CHECK(lab_plan(&pair,0) && lab_confirm(&pair,1));
    CHECK(lab_plan(&pair,0) && pair.pending.kind==HOLD && lab_confirm(&pair,2));
    CHECK(lab_plan(&pair,1) && pair.pending.kind==REAL && !pair.enabled);
    lab_session bad={.buffers=1,.first_tag=1};
    CHECK(!lab_plan(&bad,0));
    bad.buffers=5;
    CHECK(!lab_plan(&bad,1));
    uint32_t times[100];
    for (unsigned i=0;i<100;i++) times[i]=100-i;
    CHECK(lab_percentile(times,100,95)==95 && lab_percentile(times,100,99)==99);
    puts("Present Lab synthetic host checks passed");
    return 0;
}
