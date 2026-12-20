#include "compare.h"
#include <stdio.h>
#include <string.h>

int sp_buttons(sp_compare *c, unsigned buttons)
{
    unsigned push = buttons & ~c->held;
    c->held = buttons;
    if (push & 0x20) c->hidden ^= 1;
    if (push & 0x80) c->capped ^= 1;
    if (push & 0x04) c->locked ^= 1;
    unsigned old=c->mode, sharp=c->sharpness;
    if (!c->failed) {
        if (push & 0x10) {
            if (c->mode&SP_NATIVE) c->mode=c->saved;
            else {
                c->saved=c->mode;
                c->mode=SP_NATIVE;
            }
        }
        if (push & 0x8000) c->mode ^= SP_UP;
        if ((push & 0x1000) && !(c->mode&SP_NATIVE)) c->mode ^= SP_FG;
        if (push & 0x40) c->sharpness=(c->sharpness+1)%4;
    }
    return !!(push&0x80) || old!=c->mode || ((c->mode&SP_UP) && sharp!=c->sharpness);
}

void sp_confirm(sp_compare *c, uint64_t now, int generated)
{
    if (!c->since) {
        c->since = now;
        c->real = c->shown = c->real10 = c->shown10 = c->samples = 0;
        return;
    }
    ++c->shown;
    c->real += !generated;
    uint64_t dt = now-c->since;
    if (dt<1000000 || generated) return;
    c->real10 = (unsigned)((10000000ull*c->real+dt/2)/dt);
    c->shown10 = (unsigned)((10000000ull*c->shown+dt/2)/dt);
    c->real = c->shown = 0;
    c->since = now;
    ++c->samples;
}

void sp_jitter(unsigned frame, float jitter[2])
{
    for (unsigned i=0;i<2;i++) {
        unsigned base = i+2, n=1+frame%32;
        float value = -.5f, step = 1;
        while (n) {
            step /= base;
            value += step*(n%base);
            n /= base;
        }
        jitter[i] = value;
    }
}

/* Five columns, low bit at the top. Only the HUD alphabet is needed. */
static const unsigned char glyph[91][5] = {
    ['0']={62,81,73,69,62},['1']={0,66,127,64,0},['2']={98,81,73,73,70},
    ['3']={34,65,73,73,54},['4']={24,20,18,127,16},['5']={39,69,69,69,57},
    ['6']={62,73,73,73,50},['7']={1,113,9,5,3},['8']={54,73,73,73,54},
    ['9']={38,73,73,73,62},['.']={0,96,96,0,0},['-']={8,8,8,8,8},
    ['A']={126,9,9,9,126},['B']={127,73,73,73,54},['C']={62,65,65,65,34},
    ['D']={127,65,65,34,28},['E']={127,73,73,73,65},['F']={127,9,9,9,1},
    ['G']={62,65,73,73,122},['H']={127,8,8,8,127},['I']={0,65,127,65,0},
    ['K']={127,8,20,34,65},['L']={127,64,64,64,64},['M']={127,2,12,2,127},
    ['N']={127,4,8,16,127},['O']={62,65,65,65,62},['P']={127,9,9,9,6},
    ['Q']={62,65,81,33,94},['V']={31,32,64,32,31},['%']={35,19,8,100,98},
    ['R']={127,9,25,41,70},['S']={38,73,73,73,50},['T']={1,1,127,1,1},
    ['U']={63,64,64,64,63},['W']={63,64,56,64,63},['X']={99,20,8,20,99},
    ['Y']={3,4,120,4,3}
};

static void text(struct radv_hud *h, unsigned row, const char *s, uint32_t color)
{
    h->colors[row]=color;
    for (unsigned k=0;*s && h->left+(k+5)*h->scale<h->x+h->width && k+5<=256;s++,k+=6) {
        unsigned ch=(unsigned char)*s;
        if (ch<sizeof glyph/sizeof glyph[0])
            for (unsigned i=0;i<5;i++) h->columns[row][k+i]=glyph[ch][i];
    }
}

void sp_hud_data(const sp_compare *c, struct radv_hud *h, int demo)
{
    *h=(struct radv_hud){.x=32,.y=32,.width=c->hidden?0:772,.height=158,
        .panel=0xff0b1120,.accent=0xff68ead4,.stripe=6,.scale=3,.left=55,.top=47,.pitch=36};
    if (c->hidden) return;
    char line[48];
    const char *profile = c->mode&SP_NATIVE ?
        (c->mode&SP_UP ? "2160P NATIVE AA" : "2160P NATIVE") :
        (c->mode&SP_UP ? "1080P FSR 3.1.6" : "1080P FSR OFF");
    snprintf(line,sizeof line,"%-15s  FG %-3s  %s  %s",profile,
        c->mode&SP_FG?"ON":"OFF",c->capped?"30 CAP":"FREE",
        c->failed?"ERROR":c->locked?"LOCKED":demo?"DEMO":"");
    text(h,0,line,0xff68ead4);
    if (c->samples)
        snprintf(line,sizeof line,"REAL %2u.%u   SHOWN %2u.%u FPS",
            c->real10/10,c->real10%10,c->shown10/10,c->shown10%10);
    else snprintf(line,sizeof line,"REAL --.-   SHOWN --.- FPS");
    text(h,1,line,0xffffffff);
    char level[8]="OFF";
    if ((c->mode&SP_UP) && c->sharpness)
        snprintf(level,sizeof level,"%u%%",25*(c->sharpness%4));
#ifdef SP_HANGAR
    const char *modes[]={"RASTER","SHADOWS","REFLECTIONS","BOTH"};
    snprintf(line,sizeof line,"UP RT %-11s  RCAS %s",modes[c->notice%4],level);
    text(h,2,line,0xffb8c7db);
    text(h,3,"SQUARE FSR  TRIANGLE FG  L1 R1 VIEW",0xffb8c7db);
#else
    snprintf(line,sizeof line,"RCAS %-3s   UP NATIVE   DOWN RCAS",level);
    text(h,2,c->failed?"EFFECTS OFF   FALLBACK":line,0xffb8c7db);
    text(h,3,c->notice_frames?(c->notice==1?"4 IMAGES SAVED":"CAPTURE FAILED"):
         c->mode&SP_NATIVE?"SQUARE AA  UP RETURN  R3 LOCK  L3 SAVE":
         "SQUARE FSR  TRIANGLE FG  R3 LOCK  L3 SAVE",0xffb8c7db);
#endif
}

void sp_hud(const sp_compare *c, uint32_t *p, int demo)
{
    if (c->hidden) return;
    struct radv_hud h;
    sp_hud_data(c,&h,demo);
    for (unsigned y=h.y;y<h.y+h.height;y++) for (unsigned x=h.x;x<h.x+h.width;x++) {
        uint32_t *v=p+y*SP_OUT_W+x;
        *v=x<h.x+h.stripe ? h.accent : h.panel+((*v>>3)&0x001f1f1f);
        if (x<h.left || y<h.top) continue;
        unsigned row=(y-h.top)/h.pitch, bit=((y-h.top)%h.pitch)/h.scale;
        if (row<4 && bit<7 && (h.columns[row][(x-h.left)/h.scale] & (1u<<bit)))
            *v=h.colors[row];
    }
}

unsigned sp_tile_index(unsigned x,unsigned y)
{
    unsigned block=(y/128)*SP_TILE_COLS+x/128;
    return (block<<14) ^ (x&3) ^ ((y&7)<<2) ^ ((x&28)<<3) ^
           ((y&120)<<3) ^ ((x&32)<<4) ^ ((x&64)<<2) ^
           ((y&8)<<7) ^ ((x&80)<<7) ^ ((y&64)<<6);
}

unsigned sp_scanout_errors(const uint32_t *tiles, const uint32_t *linear)
{
    unsigned errors=0;
    for (unsigned y=0;y<SP_OUT_H;y+=17) for (unsigned x=0;x<SP_OUT_W;x+=19) {
        unsigned pos=sp_tile_index(x,y);
        uint32_t a=tiles[pos], b=linear[y*SP_OUT_W+x];
        for (int i=0;i<3;i++,a>>=8,b>>=8) {
            int diff=(int)(a&255)-(int)(b&255);
            if (diff>1 || diff< -1) { ++errors; break; }
        }
    }
    return errors;
}

/* A 4x4 SW_64KB_R_X microtile fills one cache line. Stream all four rows
 * together so VideoOut never needs a second pass to flush 32 MiB. */
static inline void store_row(uint32_t *dst, const uint32_t *src)
{
#if defined(__x86_64__)
    typedef uint32_t row4 __attribute__((vector_size(16)));
    row4 v;
    memcpy(&v,src,sizeof v);
    __asm__ volatile("movntdq %1, (%0)" :: "r"(dst), "x"(v) : "memory");
#else
    memcpy(dst,src,16);
#endif
}

void sp_scanout(uint32_t *dst, const uint32_t *src, const sp_compare *c, int demo)
{
    static uint32_t top[SP_HUD_ROWS*SP_OUT_W];
    static unsigned columns[SP_OUT_W/4];
    if (!columns[1]) for (unsigned x=0;x<SP_OUT_W;x+=4)
        columns[x/4]=(x/128<<14) ^ ((x&28)<<3) ^ ((x&32)<<4) ^ ((x&64)<<2) ^ ((x&80)<<7);
    if (!c->hidden) {
        if (c->failed && !(c->mode&SP_NATIVE)) {
            for (unsigned y=0;y<SP_HUD_ROWS;y++) for (unsigned x=0;x<SP_OUT_W;x++)
                top[y*SP_OUT_W+x]=src[(y/2)*SP_W+x/2];
        } else memcpy(top,src,sizeof top);
        sp_hud(c,top,demo);
    }
    for (unsigned y=0;y<SP_OUT_H;y+=4) {
        uint32_t *tiles=dst+((y/128)*SP_TILE_COLS<<14);
        unsigned row=((y&7)<<2) ^ ((y&120)<<3) ^ ((y&8)<<7) ^ ((y&64)<<6);
        int overlay=!c->hidden && y<SP_HUD_ROWS;
        int expand=c->failed && !(c->mode&SP_NATIVE) && !overlay;
        const uint32_t *line=expand ? src+(y/2)*SP_W : (overlay ? top : src)+y*SP_OUT_W;
        for (unsigned x=0;x<SP_OUT_W;x+=4) {
            uint32_t *p=tiles+(row^columns[x/4]);
            if (expand) {
                for (unsigned i=0;i<2;i++) {
                    const uint32_t *s=line+i*SP_W+x/2;
                    uint32_t twice[]={s[0],s[0],s[1],s[1]};
                    store_row(p+8*i,twice);
                    store_row(p+8*i+4,twice);
                }
            } else for (unsigned i=0;i<4;i++) store_row(p+i*4,line+x+i*SP_OUT_W);
        }
    }
#if defined(__x86_64__)
    __asm__ volatile("mfence" ::: "memory");
#endif
}
