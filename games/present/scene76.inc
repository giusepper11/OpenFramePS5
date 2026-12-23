/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc.h>
#include <ps5platform/agc.h>
#include "../display_pattern.h"
#include "native_graph/memory.inc"

static struct memory sources,generated;
static uint64_t ready[2];
static int unsafe_gpu;
unsigned half76;
#include "scene69.inc"

static void hud76(uint32_t *p)
{
    const char label[]="OPENFRAME 1080";
    for (unsigned i=0;i<sizeof label-1;i++) for (unsigned x=0;x<40;x++)
        for (unsigned y=0;y<56;y++)
            if (glyph[(unsigned)label[i]][x/8]&(1u<<(y/8))) {
                unsigned k=display_tile(64+48*i+x,64+y,LAB_COLS);
                p[k]=0xffffffff;
            }
    flush(p,LAB_COLS*65536);
}

static int get76(unsigned id)
{
    if (source68(ORBIT,id)) return 0;
    ready[id%2]=id;
    uint32_t *p=endpoint69(id%2);
    flush(p,LAB_COLS*65536);
    hud76(p);
    return 1;
}

/* Leave both SDK endpoints intact. Swap red and blue only for scanout. */
#include "convert55.h"
#include "native_graph/convert_record55.h"
enum { CMD_WORDS=65536, MARKER=0x7176 };
static struct memory command;
#include "native_graph/batch.inc"

static int show76(display *d,unsigned slot,void *p)
{
    const struct ngs_header *shader=(const void *)convert55_swap76;
    uint32_t *table=(uint32_t *)command.ptr+COMMAND_STRIDE;
    uint8_t *code=(uint8_t *)command.ptr+ALIGN/2;
    if (!native_convert55_place(shader,sizeof convert55_swap76,code,(uintptr_t)code,ALIGN/2) ||
        shader->table_bytes!=32) return 0;
    ng_desc_storage_buffer(table,(uintptr_t)p,LAB_WORDS*4);
    ng_desc_storage_buffer(table+4,(uintptr_t)d->base+slot*STRIDE,LAB_WORDS*4);
    flush(code,shader->code_bytes);
    flush(table,32);
    struct batch b=begin_batch(0);
    return !ng_emit_dispatch(&b.out,shader,(uintptr_t)code,(uintptr_t)table,240,144) &&
           send_batch(&b) && wait_batch(&b);
}

#ifdef LAB_SOURCE79
#include "source79.inc"
#else
static int generate76(unsigned id)
{
    if (of_agc_submit_frame(id%2,id,1)) return 0;
    int rc=of_agc_generate_frame(1);
    if (rc==OF_AGC_IN_FLIGHT) unsafe_gpu=1;
    return !rc;
}

enum { Q76=32,STEP76=8 };
static uint32_t samples76[Q76][LAB_W/STEP76*(LAB_H/STEP76)];
static int quality76(void)
{
    if (of_agc_enable(0) || of_agc_enable(1)) return 0;
    for (half76=0;half76<2;half76++) {
        uint64_t sum=0,sq=0,large=0,hud=0,sites=0,hits=0;
        for (unsigned i=0;i<Q76+1-half76;i++) {
            if ((i && launch69(i)) || !get76(i)) return 0;
            if (!half76) {
                if (!i) {
                    if (of_agc_submit_frame(0,0,1)) return 0;
                    continue;
                }
                if (!generate76(i)) return 0;
            }
            unsigned j=i+half76-1,k=0;
            uint32_t *p=half76?endpoint69(i%2):generated.ptr;
            flush(p,LAB_WORDS*4);
            for (unsigned y=j/8;y<LAB_H;y+=STEP76) for (unsigned x=j%8;x<LAB_W;x+=STEP76) {
                uint32_t v=p[display_tile(x,y,LAB_COLS)];
                if (!half76) { samples76[j][k++]=v; continue; }
                uint32_t m=samples76[j][k++];
                int big=0,region=x>=64 && x<736 && y>=64 && y<120;
                for (unsigned c=0;c<24;c+=8) {
                    int e=(int)((m>>c)&255)-(int)((v>>c)&255);
                    if (e<0) e=-e;
                    sum+=e; sq+=e*e; big|=e>=32;
                    if (region) hud+=e;
                }
                hits+=region;
                sites++; large+=big;
            }
        }
        if (half76) LOG("76 sites=%llu sum=%llu sq=%llu large=%llu hud=%llu hits=%llu\n",
            (unsigned long long)sites,(unsigned long long)sum,(unsigned long long)sq,
            (unsigned long long)large,(unsigned long long)hud,(unsigned long long)hits);
    }
    half76=0;
    return 1;
}

static int run76(display *d,unsigned flow)
{
    LOG("76 flow=%u 1080p SDR\n",flow);
    of_agc_profile p={LAB_W,LAB_H,flow,OF_AGC_SDR8,OF_AGC_SDR8,OF_AGC_BT709,
                      OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
    of_agc_requirements r;
    if (of_agc_query(&p,&r) || r.input_bytes>STRIDE || r.output_bytes>STRIDE) return 0;
    of_agc_config c={.abi=OF_AGC_ABI,.budget=r.peak_bytes};
    if (of_agc_initialize_profile(&c,&p)) return 0;
    for (unsigned i=0;i<3;i++) {
        of_agc_surface s={(uintptr_t)(i==2?generated.ptr:endpoint69(i)),STRIDE,LAB_W,LAB_H,0,OF_AGC_SDR8};
        if (of_agc_register_surface(i,&s)) return 0;
    }
    if (!get76(0) || of_agc_submit_frame(0,0,1)) return 0;
    unsigned tag=flow*1000,fallback=0;
    uint64_t shown;
    if (!show76(d,0,endpoint69(0))) return 0;
    if (launch69(1) || !flip(d,0,tag,&shown,&fallback)) return 0;
    for (unsigned i=1;i<=LAB_PAIRS;i++) {
        if (!get76(i) || !generate76(i)) return 0;
        of_agc_telemetry t=of_agc_get_telemetry();
        if (!show76(d,1,generated.ptr)) return 0;
        uint64_t a,b;
        if (!flip(d,1,tag+2*i-1,&a,&fallback)) return 0;
        if (!show76(d,0,endpoint69(i%2))) return 0;
        if ((i<LAB_PAIRS && launch69(i+1)) || !flip(d,0,tag+2*i,&b,&fallback) ||
            a<=shown || b<=a) return 0;
        LOG("76 pair=%u real=%u added=%u gpu=%u dt=%u,%u\n",i,(unsigned)t.real_ns,
            (unsigned)t.added_ns,(unsigned)t.generation_ns,(unsigned)(a-shown),(unsigned)(b-a));
        shown=b;
    }
    LOG("76 pairs=%u fallback=%u\n",(unsigned)of_agc_get_stats().pairs,fallback);
    return flip(d,-1,tag+500,NULL,NULL) && quality76() && !of_agc_shutdown();
}

int main(void)
{
    display d={.video=-1};
    LOG("76 start\n");
    int ok=!sceAgcInit(PS5_AGC_INIT_VERSION) && open_display(&d,2) &&
        alloc(&command,ALIGN,3,NULL) && alloc(&sources,2*STRIDE,3,NULL) && alloc(&generated,STRIDE,3,NULL) &&
        viewer_open(&dev68) && attach68();
    if (ok) {
        peak68[0]=(unsigned)viewer_bytes(1);
        LOG("76 viewer=%u\n",peak68[0]);
        ok=run76(&d,33) && run76(&d,50);
    }
    if (!unsafe_gpu) close68();
    if (unsafe_gpu || !close_display(&d) || !release(&generated) || !release(&sources) || !release(&command)) ok=0;
    LOG("76 %s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
#endif
