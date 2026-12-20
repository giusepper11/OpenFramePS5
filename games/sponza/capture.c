#include "capture.h"
#include <stdio.h>

#ifdef SP_PS5
#define DIRECTORY "/data/"
#else
#define DIRECTORY ""
#endif

static void path(char name[96], unsigned set, unsigned slot)
{
    static const char *labels[]={"1080p","fsr-rcas0","fsr-rcas50","native"};
    snprintf(name,96,DIRECTORY "OpenFrame-Sponza-%03u-%s.bmp",set,labels[slot]);
}

static void profile(sp_capture *a, sp_compare *c)
{
    const unsigned modes[]={0,SP_UP,SP_UP,SP_NATIVE};
    c->mode=modes[a->slot];
    c->sharpness=a->slot==2 ? 2 : 0;
    c->locked=1;
    a->sample=0;
}

int sp_begin(sp_capture *a, sp_compare *c, unsigned requested_set)
{
    if (c->failed || a->set || requested_set>999) return 0;
    for (unsigned set=requested_set?requested_set:1;set<=(requested_set?requested_set:999);set++) {
        if (!requested_set && ((set>=101 && set<=106) || (set>=201 && set<=206) ||
            (set>=401 && set<=406) || (set>=501 && set<=506) || (set>=601 && set<=606) ||
            (set>=701 && set<=706) || (set>=801 && set<=806) || (set>=811 && set<=816) ||
            (set>SP_VIEW_BASE && set<=SP_VIEW_BASE+6))) continue;
        unsigned slot=0;
        for (;slot<4;slot++) {
            char name[96];
            path(name,set,slot);
            FILE *f=fopen(name,"rb");
            if (f) { fclose(f); break; }
        }
        if (slot!=4) continue;
        *a=(sp_capture){set,0,0,c->mode,c->sharpness,c->locked};
        profile(a,c);
        return 1;
    }
    return 0;
}

unsigned sp_next_view(sp_capture *a, sp_compare *c, unsigned after)
{
    while (after<6) {
        ++after;
        if (sp_begin(a,c,SP_VIEW_BASE+after)) return after;
    }
    return 0;
}

void sp_finish(sp_capture *a, sp_compare *c)
{
    c->mode=c->failed ? 0 : a->mode;
    c->sharpness=a->sharpness;
    c->locked=a->locked;
    a->set=0;
}

int sp_collect(sp_capture *a, sp_compare *c, const uint32_t *pixels)
{
    if (!a->set || !pixels || c->failed) return -1;
    if (++a->sample < ((c->mode&SP_UP)?32u:1u)) return 0;
    /* Top-down, uncompressed 32-bit BMP. The readback is already BGRA. */
    enum { bytes=SP_OUT_W*SP_OUT_H*4 };
    const uint32_t fields[]={54+bytes,0,54,40,SP_OUT_W,(uint32_t)-SP_OUT_H,
                             1u|(32u<<16),0,bytes,0,0,0,0};
    char name[96];
    path(name,a->set,a->slot);
    FILE *f=fopen(name,"wb");
    if (!f) return -1;
    int ok=fwrite("BM",1,2,f)==2 && fwrite(fields,1,sizeof fields,f)==sizeof fields &&
           fwrite(pixels,1,bytes,f)==bytes;
    if (fclose(f) || !ok) return -1;
    if (++a->slot==4) return 2;
    profile(a,c);
    return 1;
}
