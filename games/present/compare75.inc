/* SPDX-License-Identifier: GPL-3.0-or-later
 * Offline, deterministic scene. One tick is half a source interval.
 * The reference is rendered at odd ticks, never fed into the graph. */
static uint32_t scene75(unsigned x,unsigned y,unsigned tick,unsigned speed)
{
    unsigned shift=tick*speed;
    unsigned u=x+shift/6, v=y+shift/12;
    unsigned grid=(u%64<3 || v%48<3)?68:0;
    unsigned r=20+grid+(u/4)%64;
    unsigned g=42+grid+(v/5)%96;
    unsigned b=60+grid+((u^v)/4)%96;
    /* A moving textured disc in front of the panning grid. */
    int dx=(int)x-520-(int)shift/2,dy=(int)y-540;
    unsigned radius=(unsigned)(dx*dx+dy*dy);
    if (radius<190*190) {
        unsigned band=((dx+dy+512)/12)&1;
        r=242; g=84+band*75; b=25+band*20;
        if (radius>172*172 || radius<48*48) { r=255; g=241; b=196; }
        if ((dx>-5 && dx<5) || (dy>-5 && dy<5)) { r=32; g=29; b=24; }
    }
    /* Fixed foreground slats occlude both moving layers. */
    if (y>=256 && y<824 && x%137<7) { r=16; g=23; b=37; }
    if (x>=64 && x<736 && y>=64 && y<120) {
        const char text[]="OPENFRAME 1080";
        unsigned col=(x-64)%48/8;
        if (col<5 && (glyph[(unsigned)text[(x-64)/48]][col]&(1u<<((y-64)/8))))
            r=g=b=255;
    }
    return 0xff000000u|(b<<16)|(g<<8)|r;
}

/* Fixed crop at the leading edge. Send only RGB, in 32-pixel chunks. */
static void crop75(const uint32_t *mid,unsigned flow)
{
    static const char hex[]="0123456789abcdef";
    for (unsigned y=0;y<64;y++) for (unsigned block=0;block<3;block++) {
        char data[193];
        for (unsigned k=0;k<32;k++) {
            unsigned x=932+32*block+k;
            unsigned rgb=flow?mid[display_tile(x,y+496,LAB_COLS)]:scene75(x,y+496,15,36);
            for (unsigned c=0;c<3;c++,rgb>>=8) {
                data[6*k+2*c]=hex[(rgb>>4)&15];
                data[6*k+2*c+1]=hex[rgb&15];
            }
        }
        data[192]=0;
        LOG("75 crop=%u row=%u part=%u %s\n",flow,y,block,data);
        sceKernelUsleep(5000);
    }
}

static int compare75(display *d,unsigned flow)
{
    for (unsigned speed=12;speed<=36;speed+=24) {
        if (of_agc_enable(1)) return OF_AGC_FAILED;
        for (unsigned i=0;i<=16;i++) {
            uint32_t *src=pixels73(d,i%2);
            for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++)
                src[display_tile(x,y,LAB_COLS)]=scene75(x,y,2*i,speed);
            sync73(src,LAB_WORDS);
            int rc=of_agc_submit_frame(i%2,i,1);
            if (rc) return rc;
            if (!i) continue;
            rc=of_agc_generate_frame(1);
            if (rc) return rc;
            uint32_t *mid=pixels73(d,2);
            sync73(mid,LAB_WORDS);
            unsigned long long abs_sum=0,square_sum=0,hud=0,motion=0;
            unsigned large=0;
            /* Rotate the sampling grid over all 16 offsets. */
            for (unsigned y=(i-1)/4;y<LAB_H;y+=4) for (unsigned x=(i-1)%4;x<LAB_W;x+=4) {
                unsigned actual=mid[display_tile(x,y,LAB_COLS)];
                unsigned ref=scene75(x,y,2*i-1,speed);
                unsigned worst=0;
                for (unsigned c=0;c<3;c++,actual>>=8,ref>>=8) {
                    int delta=(int)(actual&255)-(int)(ref&255);
                    unsigned error=(unsigned)(delta<0?-delta:delta);
                    abs_sum+=error;
                    square_sum+=error*error;
                    if (error>worst) worst=error;
                    if (x>=64 && x<736 && y>=64 && y<120) hud+=error;
                    if (x>=256 && x<1344 && y>=320 && y<760) motion+=error;
                }
                large+=worst>=32;
            }
            LOG("75 flow=%u speed=%u pair=%u abs=%llu sq=%llu hud=%llu motion=%llu large=%u\n",
                flow,speed,i,abs_sum,square_sum,hud,motion,large);
            if (speed==36 && i==8) {
                if (flow==33) crop75(mid,0);
                crop75(mid,flow);
            }
        }
    }
    return OF_AGC_OK;
}
