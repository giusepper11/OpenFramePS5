#include "compare.h"
#include "capture.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>

/* Independent scalar address expression from the 1080p VideoOut probe. */
static unsigned address(unsigned x, unsigned y)
{
    unsigned block=(y/128)*30+x/128;
    return (block<<14) ^ (x&3) ^ ((y&7)<<2) ^ ((x&28)<<3) ^
           (((y&120)<<3) ^ ((x&32)<<4) ^ ((x&64)<<2)) ^
           ((y&8)<<7) ^ ((x&80)<<7) ^ ((y&64)<<6);
}

int main(void)
{
    sp_compare s={0};
    unsigned buttons[]={0x8000,0x1000,0x8000,0x1000};
    unsigned modes[]={1,3,2,0};
    for (unsigned i=0;i<4;i++) {
        assert(sp_buttons(&s,buttons[i]) && s.mode==modes[i]);
        assert(!sp_buttons(&s,buttons[i]) && s.mode==modes[i]);
        assert(!sp_buttons(&s,0));
    }
    assert(sp_buttons(&s,0x9000) && s.mode==3);
    assert(!sp_buttons(&s,4) && s.locked);
    assert(!sp_buttons(&s,4) && s.locked);
    assert(sp_buttons(&s,0x10) && s.mode==SP_NATIVE);
    assert(!sp_buttons(&s,0x1000) && s.mode==SP_NATIVE);
    assert(sp_buttons(&s,0x8000) && s.mode==(SP_NATIVE|SP_UP));
    for (unsigned i=1;i<=4;i++) {
        assert(sp_buttons(&s,0x40) && s.sharpness==i%4);
        assert(!sp_buttons(&s,0x40));
        sp_buttons(&s,0);
    }
    assert(sp_buttons(&s,0x10) && s.mode==3 && s.locked);
    assert(!sp_buttons(&s,4) && !s.locked);
    assert(sp_buttons(&s,0x9000) && !s.mode);
    assert(sp_buttons(&s,0x80) && s.capped);
    sp_confirm(&s,1,0);
    for (unsigned i=1;i<=60;i++) sp_confirm(&s,1+i*1000000ull/60,i%2);
    assert(s.real10==300 && s.shown10==600);
    s.since=0;
    sp_confirm(&s,2000000,0);
    assert(!s.samples && !s.shown10);
    for (unsigned i=1;i<=30;i++) sp_confirm(&s,2000000+i*1000000ull/30,0);
    assert(s.real10==300 && s.shown10==300);
    float a[2],b[2];
    for (unsigned i=0;i<32;i++) {
        sp_jitter(i,a);
        sp_jitter(i+32,b);
        assert(!memcmp(a,b,sizeof a) && a[0]>-.5f && a[0]<.5f && a[1]>-.5f && a[1]<.5f);
    }
    static uint32_t pixels[3840*2160], tiled[SP_TILE_WORDS] __attribute__((aligned(64)));
    assert(SP_W==1920 && SP_H==1080 && SP_OUT_W==3840 && SP_OUT_H==2160);
    assert(SP_TILE_WORDS==30*17*16384);
    for (unsigned i=0;i<3840*2160;i++) pixels[i]=i+1;
    sp_buttons(&s,0x20);
    sp_scanout(tiled,pixels,&s,0);
    assert(!sp_scanout_errors(tiled,pixels));
    tiled[0]+=2;
    assert(sp_scanout_errors(tiled,pixels)==1);
    tiled[0]-=2;
    for (unsigned y=0;y<2160;y++) for (unsigned x=0;x<3840;x++)
        assert(tiled[address(x,y)]==y*3840+x+1);
    sp_buttons(&s,0);
    sp_buttons(&s,0x20);
    sp_scanout(tiled,pixels,&s,0);
    assert(tiled[address(32,32)]==0xff68ead4 && tiled[address(1920,1080)]==1080*3840+1921);
    assert(pixels[32*3840+32]==32*3840+33);
    /* The Q in SQUARE used to be blank. */
    assert(tiled[address(55+18,158)]==0xffb8c7db);
    s.failed=1;
    assert(!sp_buttons(&s,0x9000) && !s.mode);
    sp_scanout(tiled,pixels,&s,0);
    for (unsigned y=0;y<2160;y++) for (unsigned x=0;x<3840;x++)
        if (y<32 || y>=190 || x<32 || x>=804)
            assert(tiled[address(x,y)]==(y/2)*1920+x/2+1);
    s.mode=SP_NATIVE;
    sp_scanout(tiled,pixels,&s,0);
    assert(tiled[address(3839,2159)]==3840*2160);
    sp_capture batch={0};
    assert(!sp_begin(&batch,&s,0));
    s=(sp_compare){.mode=3,.sharpness=3};
    assert(sp_begin(&batch,&s,1) && batch.set==1);
    for (unsigned slot=0;slot<4;slot++) {
        assert(s.locked && s.mode==(slot==0?0:slot==3?SP_NATIVE:SP_UP));
        assert(s.sharpness==(slot==2?2:0));
        if (s.mode==SP_UP)
            for (int i=0;i<31;i++) assert(!sp_collect(&batch,&s,pixels));
        assert(sp_collect(&batch,&s,pixels)==(slot==3?2:1));
    }
    sp_finish(&batch,&s);
    assert(s.mode==3 && s.sharpness==3 && !s.locked);
    assert(!sp_begin(&batch,&s,1) && sp_begin(&batch,&s,0) && batch.set==2);
    FILE *file=fopen("OpenFrame-Sponza-001-native.bmp","rb");
    assert(file && getc(file)=='B' && getc(file)=='M');
    assert(!fseek(file,54,SEEK_SET));
    assert(fread(tiled,1,sizeof pixels,file)==sizeof pixels);
    assert(!memcmp(tiled,pixels,sizeof pixels) && getc(file)==EOF);
    assert(!fclose(file));
    sp_finish(&batch,&s);
    for (unsigned i=0;i<6;i++) {
        assert(sp_next_view(&batch,&s,i)==i+1 && batch.set==301+i);
        sp_finish(&batch,&s);
    }
    assert(!sp_next_view(&batch,&s,6));
    file=fopen("OpenFrame-Sponza-301-native.bmp","wb");
    assert(file && !fclose(file));
    assert(sp_next_view(&batch,&s,0)==2 && batch.set==302);
    assert(!remove("OpenFrame-Sponza-301-native.bmp"));
    return 0;
}
