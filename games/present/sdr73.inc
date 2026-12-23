/* SPDX-License-Identifier: GPL-3.0-or-later
 * Cooperating renderer. Achromatic RGBA8 also scans out as BGRA8. */
#include <openframe/agc.h>
#include <ps5platform/agc.h>
#include "../display_pattern.h"

static uint32_t *pixels73(display *d,unsigned slot)
{
    return (uint32_t *)((char *)d->base+slot*STRIDE);
}

static void sync73(uint32_t *p,unsigned words)
{
    for (unsigned i=0;i<words;i+=16)
        __asm__ volatile("clflushopt %0" : "+m"(p[i]) : : "memory");
    __asm__ volatile("mfence" ::: "memory");
}

static void source73(uint32_t *p,unsigned frame)
{
    if (frame<2) {
        for (unsigned x=0;x<LAB_W;x++) {
            unsigned v=x*255/(LAB_W-1);
            for (unsigned y=0;y<LAB_H;y++)
                p[display_tile(x,y,LAB_COLS)]=0xff000000u+v*0x010101u;
        }
        const char text[]="OPENFRAME 1080";
        for (unsigned x=0;x<sizeof(text)-1;x++)
            for (unsigned i=0;i<40;i++) for (unsigned j=0;j<56;j++)
                if (glyph[(unsigned)text[x]][i/8]&(1u<<(j/8)))
                    p[display_tile(64+48*x+i,64+j,LAB_COLS)]=0xffffffff;
    }
    /* Only update the moving strip after both inputs are initialized. */
    unsigned left=128+frame*12;
    for (unsigned x=0;x<LAB_W;x++) {
        unsigned v=x>=left && x<left+128?240:16;
        for (unsigned y=512;y<640;y++)
            p[display_tile(x,y,LAB_COLS)]=0xff000000u+v*0x010101u;
    }
    if (frame<2) sync73(p,LAB_WORDS);
    else sync73(p+4*LAB_COLS*16384,LAB_COLS*16384);
}

#ifdef LAB_COMPARE74
#include "compare74.inc"
#elif defined(LAB_COMPARE75)
#include "compare75.inc"
#endif

static int run73(display *d,unsigned window)
{
    of_agc_profile p={LAB_W,LAB_H,33,OF_AGC_SDR8,OF_AGC_SDR8,OF_AGC_BT709,
                      OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
#ifdef LAB_COMPARE75
    if (window%2) p.flow=50;
    LOG("build=75 window=%u flow=%u synthetic AGC SDK 1080p SDR X2\n",window,p.flow);
#endif
    of_agc_requirements r;
    if (of_agc_query(&p,&r) || r.input_bytes>STRIDE || r.output_bytes>STRIDE ||
        r.peak_bytes+3*STRIDE>64u*1024*1024) return 0;
    if (!window && (sceAgcInit(PS5_AGC_INIT_VERSION) || !open_display(d,3))) return 0;
    of_agc_config c={.abi=OF_AGC_ABI,.budget=r.peak_bytes};
    if (of_agc_initialize_profile(&c,&p) || of_agc_shutdown() ||
        of_agc_initialize_profile(&c,&p)) return 0;
    of_agc_stats m=of_agc_get_stats();
    LOG("73 fixed=%llu work=%llu commands=%llu display=%u peak=%llu\n",
        (unsigned long long)m.fixed_bytes,(unsigned long long)m.work_bytes,
        (unsigned long long)m.command_bytes,d->bytes,(unsigned long long)(r.peak_bytes+d->bytes));
    int ok=0;
    if (m.fixed_bytes!=r.fixed_bytes || m.work_bytes!=r.work_bytes ||
        m.command_bytes!=r.command_bytes) goto done;
    for (unsigned i=0;i<3;i++) {
        of_agc_surface s={(uintptr_t)pixels73(d,i),STRIDE,LAB_W,LAB_H,0,OF_AGC_SDR8};
        if (of_agc_register_surface(i,&s)) goto done;
    }
    unsigned tag=7300+window*1000;
    source73(pixels73(d,0),0);
    source73(pixels73(d,1),1);
    /* A deliberate discontinuity must leave real presentation usable. */
    if (of_agc_submit_frame(0,0,1) || of_agc_submit_frame(1,2,1)!=OF_AGC_BYPASS ||
        !flip(d,1,tag,NULL,NULL) || of_agc_enable(1) ||
        of_agc_submit_frame(0,0,1)) goto done;
    unsigned fallback=0;
    uint64_t shown=0;
    if (!flip(d,0,tag+1,&shown,&fallback)) goto done;
    uint64_t allocations=of_agc_get_telemetry().allocations;
    for (unsigned i=0;i<LAB_PAIRS;i++) {
        unsigned next=(i+1)%2;
        if (i) source73(pixels73(d,next),i+1);
        if (of_agc_submit_frame(next,i+1,1)) goto done;
        int rc=of_agc_generate_frame(1);
        if (rc==OF_AGC_IN_FLIGHT) return -1;
        if (rc) goto done;
        of_agc_telemetry t=of_agc_get_telemetry();
        uint32_t *mid=pixels73(d,2);
        unsigned x=128+i*12;
        unsigned edge=display_tile(x+6,560,LAB_COLS);
        unsigned hud=display_tile(65,80,LAB_COLS);
        unsigned dark=display_tile(32,300,LAB_COLS);
        sync73(mid+(edge&~15u),16);
        sync73(mid+(hud&~15u),16);
        sync73(mid+(dark&~15u),16);
        unsigned a=mid[edge]&255,b=mid[hud]&255,g=mid[dark]&255;
        uint64_t middle,end;
        if (!flip(d,2,tag+2+2*i,&middle,&fallback) ||
            !flip(d,next,tag+3+2*i,&end,&fallback) || middle<=shown || end<=middle) goto done;
        LOG("73 pair=%u seed=%u real=%u added=%u gpu=%u dt=%u,%u edge=%u hud=%u dark=%u\n",
            i,(unsigned)t.seed_ns,(unsigned)t.real_ns,(unsigned)t.added_ns,
            (unsigned)t.generation_ns,(unsigned)(middle-shown),(unsigned)(end-middle),a,b,g);
        shown=end;
    }
    m=of_agc_get_stats();
    of_agc_telemetry t=of_agc_get_telemetry();
    LOG("73 generated=%u displayed_mid=%u real=%u fallback_clock=%u bypass=%u allocations=%u new=%u\n",
        (unsigned)m.pairs,LAB_PAIRS,LAB_PAIRS+1,fallback,(unsigned)t.bypasses,
        (unsigned)t.allocations,(unsigned)(t.allocations-allocations));
    ok=m.pairs==LAB_PAIRS && m.seeds==1 && t.allocations==allocations && t.bypasses==1;
#if defined(LAB_COMPARE74) || defined(LAB_COMPARE75)
    if (ok && !flip(d,-1,tag+500,NULL,NULL)) ok=0;
    if (ok && window<2) {
#ifdef LAB_COMPARE75
        int status=compare75(d,p.flow);
#else
        int status=compare74(d);
#endif
        if (status==OF_AGC_IN_FLIGHT) return -1;
        ok=status==OF_AGC_OK;
    }
#endif
done:
    return !of_agc_shutdown() && ok;
}

int main(void)
{
    display d={.video=-1};
#if defined(LAB_COMPARE74) || defined(LAB_COMPARE75)
    int ok=1;
    for (unsigned window=0;window<4 && ok==1;window++) {
#ifdef LAB_COMPARE74
        lab_reference74=!(window%2);
        LOG("build=74 window=%u reference=%d synthetic AGC SDK 1080p SDR Flow33 X2\n",
            window,lab_reference74);
#endif
        ok=run73(&d,window);
    }
#else
    LOG("build=73 synthetic AGC SDK 1080p SDR Flow33 X2\n");
    int ok=run73(&d,0);
#endif
    if (ok<0 || !close_display(&d)) ok=0;
    LOG("73 %s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
