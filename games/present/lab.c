#include "lab.h"
#ifdef LAB_VIEWER
#include "gpu.h"
#if defined(LAB_NGP) && !defined(LAB_NATIVE56)
#include "ngp.h"
#endif
#endif
#include "../display_pattern.h"
#include <stdio.h>
#include <stdlib.h>

int lab_plan(lab_session *s, unsigned enabled)
{
    if (s->buffers<2 || s->buffers>4 || s->pending.tag || !s->first_tag ||
        s->shown>=0x7fffffffu-s->first_tag) return 0;
    if (s->mode>=MODES || s->scene>=SCENES || s->first_slot>=s->buffers) return 0;
    unsigned i=s->shown, b=s->mode==DIRECT?i:(i+1)/2;
    if (b>LAB_PAIRS) return 0;
    if (!i || (i&1)) s->enabled=!!enabled;
    enum lab_kind kind=s->mode==DIRECT || !(i&1)?REAL:s->enabled?MID:HOLD;
    unsigned a=kind==REAL?b:b-1;
    s->pending=(lab_frame){s->first_tag+i,(s->first_slot+i)%s->buffers,a,b,kind};
    return 1;
}

int lab_confirm(lab_session *s, unsigned tag)
{
    if (!tag || tag!=s->pending.tag) return 0;
    s->pending.tag=0;
    ++s->shown;
    return 1;
}

static void rect(uint32_t *p,unsigned x,unsigned y,unsigned w,unsigned h,uint32_t color)
{
    for (unsigned j=y;j<y+h;j++) for (unsigned i=x;i<x+w;i++)
        p[display_tile(i,j,LAB_COLS)]=color;
}

static void label(uint32_t *p,unsigned y,unsigned scale,const char *text,uint32_t color)
{
    for (unsigned x=144;*text && x+5*scale<=LAB_W;x+=6*scale,text++) {
        unsigned c=(unsigned char)*text;
        if (c>=sizeof glyph/sizeof glyph[0]) continue;
        for (unsigned i=0;i<5;i++) for (unsigned j=0;j<7;j++)
            if (glyph[c][i]&(1u<<j)) rect(p,x+i*scale,y+j*scale,scale,scale,color);
    }
}

uint64_t lab_deadline(unsigned id)
{
    return (uint64_t)id*1001000/30;
}

#ifdef LAB_VIEWER
/* Probe a grid on the finished output before the diagnostic HUD. */
unsigned lab_signature(const uint32_t *dst)
{
#if defined(LAB_NGP) && !defined(LAB_HOST)
    (void)dst;
    return gpu_summary()[0];
#else
    unsigned value=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        value=(value^dst[display_tile(x,y,LAB_COLS)])*16777619u;
    return value;
#endif
}
#endif

#ifdef LAB_NGP
static unsigned distinct;
unsigned lab_distinct(void) { return distinct; }
#endif

unsigned lab_check(const uint32_t *dst,const lab_frame *f,unsigned scene)
{
#if defined(LAB_NGP) && !defined(LAB_HOST)
    (void)dst;
    (void)scene;
    const uint32_t *r=gpu_summary();
    distinct=r[1]==7;
    return f->kind==MID ? !r[2] : r[1]==0;
#elif defined(LAB_VIEWER)
    (void)scene;
    const uint32_t *a=gpu_history(f->a), *b=f->kind==MID?gpu_history(f->b):a;
    if (!a || !b) return 0;
#ifdef LAB_NGP
    const uint32_t *mid=f->kind==MID?ngp_pixels():NULL;
    if (f->kind==MID && !mid) return 0;
    unsigned different=0;
#endif
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240) {
        unsigned i=y*LAB_W+x;
        uint32_t expected=0;
        for (unsigned shift=0;shift<32;shift+=8)
            expected|=(((a[i]>>shift&255)+(b[i]>>shift&255))/2)<<shift;
#ifdef LAB_NGP
        if (mid) {
            if ((mid[i]>>24)!=255) return 0;
            if ((mid[i]^expected)&0xffffffu) different|=1;
            if ((mid[i]^a[i])&0xffffffu) different|=2;
            if ((mid[i]^b[i])&0xffffffu) different|=4;
            expected=mid[i];
        }
#endif
        if (dst[display_tile(x,y,LAB_COLS)]!=expected) return 0;
    }
#ifdef LAB_NGP
    distinct=different==7;
#endif
    return 1;
#else
    unsigned parity=f->kind==MID?127:255*(f->a&1);
    unsigned id=f->kind==MID?f->a+f->b:f->a*2;
    uint32_t expected=0xff000000u|((scene==ORBIT?41u:83u)<<16)|(parity<<8)|id;
    return dst[display_tile(0,0,LAB_COLS)]==expected &&
           dst[display_tile(960,0,LAB_COLS)]==expected &&
           dst[display_tile(1919,1079,LAB_COLS)]==expected;
#endif
}

void lab_overlay(uint32_t *dst,const lab_session *s)
{
    const lab_frame *f=&s->pending;
    const uint32_t white=0xfff3f8ff, mint=0xff43ecca, amber=0xffffb554;
    uint32_t accent=f->kind==MID?amber:f->kind==HOLD?0xff98aac5:mint;
    const char *mode=s->mode==DIRECT?"DIRECT":!s->enabled?"HOLD":s->mode==PACED?"PACED X2":"BUFFERED X2";
    char line[80];
#ifdef LAB_MULTI26
    unsigned stage=(s->first_tag-1)/(LAB_SAMPLES+1);
#ifdef LAB_X2_28
    unsigned factor=2;
#else
    unsigned factor=2+stage%3;
#endif
    (void)mode;
#ifdef LAB_X2_28
    snprintf(line,sizeof line,"LAB 28   X2   %s   FILTER %u",stage<4?"NORMAL":"FAST",stage%4);
#elif defined(LAB_REFERENCE27)
    snprintf(line,sizeof line,"LAB 27   SPONZA   %s X%u",stage<3?"NORMAL":"FAST",factor);
#else
    snprintf(line,sizeof line,"LAB 26   SPONZA   PACED X%u",factor);
#endif
#elif defined(LAB_DISPLAY25)
    unsigned stage=(s->first_tag-1)/(LAB_SAMPLES+1);
    snprintf(line,sizeof line,"LAB %u   SPONZA   PHASE %u   %s",stage<6?24:25,stage,mode);
#elif defined(LAB_CAPTURE23)
    unsigned stage=(s->first_tag-1)/(LAB_SAMPLES+1);
    snprintf(line,sizeof line,"LAB %u   %s   PHASE %u   %s",stage<3?21:stage<7?22:23,
             stage<3?"SPONZA":"DRIFT GATE",stage,s->enabled?mode:"DIRECT");
#elif defined(LAB_LIVE41)
    snprintf(line,sizeof line,"LAB 41   SPONZA   OGM   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_VARIABLE30)
    snprintf(line,sizeof line,"LAB 30   SPONZA   %s   %s",
             s->first_tag==1?"IMMEDIATE":"SPACED",mode);
#elif defined(LAB_DEADLINE29)
    snprintf(line,sizeof line,"LAB 29   SPONZA   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_GEN20)
    snprintf(line,sizeof line,"LAB 20   " LAB_NAME "   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_GPU19)
    snprintf(line,sizeof line,"LAB 19   " LAB_NAME "   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_API18)
    snprintf(line,sizeof line,"LAB 18   " LAB_NAME "   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_PORTABLE17)
    snprintf(line,sizeof line,"LAB 17   " LAB_NAME "   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_INTEGRATED16)
    snprintf(line,sizeof line,"LAB 16   FLOW 33   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_NATIVE56) && defined(LAB_QUALITY15)
    snprintf(line,sizeof line,"LAB 55   AGC   %s",mode);
#elif defined(LAB_GUARD61)
    snprintf(line,sizeof line,"LAB 61   AGC   %s",mode);
#elif defined(LAB_LONG59)
    snprintf(line,sizeof line,"LAB 59   AGC   %s",mode);
#elif defined(LAB_OVERLAP58)
    snprintf(line,sizeof line,"LAB 58   AGC   %s",mode);
#elif defined(LAB_BATCH57)
    snprintf(line,sizeof line,"LAB 57   AGC   %s",mode);
#elif defined(LAB_NATIVE56)
    snprintf(line,sizeof line,"LAB 56   AGC   %s",mode);
#elif defined(LAB_SOLO54)
    snprintf(line,sizeof line,"LAB 54   AUTO   %s",mode);
#elif defined(LAB_RECOVER54)
    snprintf(line,sizeof line,"LAB %u   AUTO   %s",53+(s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_CONT52)
    snprintf(line,sizeof line,"LAB %u   AUTO   %s",52+(s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_AUTO51)
    snprintf(line,sizeof line,"LAB 51   AUTO   WINDOW %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_GRAPH50)
    snprintf(line,sizeof line,"LAB 50   FLOW 33   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_QUALITY15)
    snprintf(line,sizeof line,"LAB 15   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_LOAD49)
    snprintf(line,sizeof line,"LAB 49   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_FLOW14)
    snprintf(line,sizeof line,"LAB 14   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_RECOVERY13)
    snprintf(line,sizeof line,"LAB 13   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),s->enabled?mode:"DIRECT");
#elif defined(LAB_GUARD12)
    snprintf(line,sizeof line,"LAB 12   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_ADAPTIVE11)
    snprintf(line,sizeof line,"LAB 11   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_LATENCY10)
    snprintf(line,sizeof line,"LAB 10   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_BENCH9)
    snprintf(line,sizeof line,"LAB 09   HANGAR RT   PHASE %u   %s",
             (s->first_tag-1)/(LAB_SAMPLES+1),mode);
#elif defined(LAB_NGP)
    snprintf(line,sizeof line,"LSFG 4.0   %s   RUN %u   %s",LAB_NAME,s->scene+1,mode);
#elif defined(LAB_VIEWER)
    snprintf(line,sizeof line,"LAB 04   %s   RUN %u   %s",LAB_NAME,s->scene+1,mode);
#else
    snprintf(line,sizeof line,"PRESENT LAB  03     %s     %s",s->scene==ORBIT?"ORBIT":"COAST",mode);
#endif
    label(dst,58,6,line,mint);
    snprintf(line,sizeof line,"%u BUFFERS    SLOT %u    FLIP %04u",s->buffers,f->slot,f->tag);
    label(dst,111,4,line,white);
#ifdef LAB_MULTI26
    if (f->kind==MID) snprintf(line,sizeof line,"ADDED %u/%u   %03u - %03u",s->shown%factor,factor,f->a,f->b);
#else
    if (f->kind==MID) snprintf(line,sizeof line,"MID   %03u - %03u",f->a,f->b);
#endif
    else snprintf(line,sizeof line,"%s  %03u",f->kind==REAL?"REAL":"HOLD",f->a);
    label(dst,994,6,line,accent);
#ifdef LAB_BENCH9
    label(dst,1050,3,"AUTOMATIC      CIRCLE  EXIT",0xff98aac5);
#else
    label(dst,1050,3,s->mode==DIRECT?"CIRCLE  EXIT":"TRIANGLE  TOGGLE      CIRCLE  EXIT",0xff98aac5);
#endif
}

static int compare(const void *a,const void *b)
{
    uint32_t x=*(const uint32_t *)a,y=*(const uint32_t *)b;
    return (x>y)-(x<y);
}

unsigned lab_percentile(uint32_t *values,unsigned count,unsigned percent)
{
    if (!count || !percent || percent>100) return 0;
    qsort(values,count,sizeof *values,compare);
    return values[(count*percent+99)/100-1];
}
