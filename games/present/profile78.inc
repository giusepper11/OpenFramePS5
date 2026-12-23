/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc.h>
#include <ps5platform/agc.h>
#include "native_graph/memory.inc"

static struct memory inputs78;
static void bars78(void *base,unsigned tiles,unsigned cols,int fp,int pq,unsigned frame)
{
    for (unsigned t=0;t<tiles;t++) {
        unsigned x=t%cols;
        if (frame>=2 && x!=cols/2) continue;
        int white=x==cols/2 ? frame%2 : x>cols/2;
        void *tile=(char *)base+65536*t;
        if (fp) {
            uint64_t v=white?UINT64_C(0x3c003c003c003c00):UINT64_C(0x3c00000000000000);
            for (unsigned j=0;j<8192;j++) ((uint64_t *)tile)[j]=v;
        } else {
            uint32_t v=pq?0xc0000000u+(white?497u*0x100401u:0):(white?0xffffffff:0xff000000);
            for (unsigned j=0;j<16384;j++) ((uint32_t *)tile)[j]=v;
        }
        flush(tile,65536);
    }
}

static int window78(display *d,unsigned h,int hdr,unsigned tag)
{
    unsigned w=h*16/9,cols=w/128;
    of_agc_profile p={w,h,33,OF_AGC_SDR8,OF_AGC_SDR8,OF_AGC_BT709,OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
    if (hdr) p=(of_agc_profile){w,h,33,OF_AGC_RX_FP16,OF_AGC_RX_PQ10,OF_AGC_BT2020,
                                OF_AGC_LINEAR,OF_AGC_PQ,OF_AGC_FULL};
    LOG("78 h=%u hdr=%d synthetic tiled Flow33\n",h,hdr);
    of_agc_requirements r;
    if (of_agc_query(&p,&r) || r.input_bytes>2*STRIDE || r.output_bytes>STRIDE) return 0;
    if (d->registered) {
        if (!flip(d,-1,tag,NULL,NULL) || sceVideoOutUnregisterBuffers(d->video,0)) return -1;
        d->registered=0;
    }
    void *mid=(char *)d->base+STRIDE;
    struct ps5_video_out_buffer b[2]={{.data=d->base},{.data=mid}};
    uint64_t attr[10]={0};
    sceVideoOutSetBufferAttribute2(attr,hdr?VIDEO46_PQ:PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,
                                   PS5_VIDEO_OUT_TILING_64KB_R_X,w,h,0,0,0);
    d->registered=checked("register78",sceVideoOutRegisterBuffers2(d->video,0,0,b,2,attr,0,NULL));
    of_agc_config c={.abi=OF_AGC_ABI,.budget=r.peak_bytes};
    if (of_agc_initialize_profile(&c,&p)) return 0;
    LOG("78 peak=%llu display=%d\n",(unsigned long long)r.peak_bytes,d->registered);
    int ok=0;
    void *in[2]={inputs78.ptr,(char *)inputs78.ptr+2*STRIDE};
    for (unsigned i=0;i<3;i++) {
        of_agc_surface s={(uintptr_t)(i==2?mid:in[i]),i==2?r.output_bytes:r.input_bytes,
                          w,h,0,i==2?p.output:p.input};
        if (of_agc_register_surface(i,&s)) goto done;
        if (i<2) bars78(in[i],r.input_bytes/65536,cols,hdr,0,i);
    }
    bars78(d->base,r.output_bytes/65536,cols,0,hdr,0);
    if (of_agc_submit_frame(0,0,1)) goto done;
    unsigned fallback=0,bad=0;
    uint64_t shown=0;
    if (d->registered && !flip(d,0,tag+1,&shown,&fallback)) goto done;
    if (d->registered) output_range(d->video,"real");
    for (unsigned i=0;i<60;i++) {
        if (of_agc_submit_frame((i+1)%2,i+1,1)) goto done;
        int rc=of_agc_generate_frame(1);
        if (rc==OF_AGC_IN_FLIGHT) return -1;
        if (rc) goto done;
        of_agc_telemetry t=of_agc_get_telemetry();
        uint64_t a=0,btime=0;
        if (d->registered) {
            if (!flip(d,1,tag+2+i*2,&a,&fallback)) goto done;
            bars78(d->base,r.output_bytes/65536,cols,0,hdr,i+3);
            if (!flip(d,0,tag+3+i*2,&btime,&fallback) || a<=shown || btime<=a) goto done;
        }
        uint32_t *lo=(uint32_t *)mid+16384,*hi=lo+(cols-3)*16384;
        flush(lo,4); flush(hi,4);
        unsigned low=*lo&(hdr?1023:255),high=*hi&(hdr?1023:255);
        bad+=low>4 || high<(hdr?492u:251u) || high>(hdr?502u:255u);
        LOG("78 pair=%u real=%u added=%u gpu=%u dt=%u,%u levels=%u,%u\n",i,
            (unsigned)t.real_ns,(unsigned)t.added_ns,(unsigned)t.generation_ns,
            (unsigned)(a-shown),(unsigned)(btime-a),low,high);
        shown=btime;
    }
    LOG("78 bad=%u fallback=%u\n",bad,fallback);
    ok=d->registered && !bad && !fallback && of_agc_get_stats().pairs==60;
done:
    if (of_agc_shutdown() || d->pending) return -1;
    return ok;
}

int main(void)
{
    display d={.video=-1};
    int ok=!sceAgcInit(PS5_AGC_INIT_VERSION) && open_display(&d,2) && alloc(&inputs78,4*STRIDE,3,NULL);
    const unsigned heights[]={1080,1440,2160};
    if (ok) for (unsigned i=0;i<6;i++) {
        int rc=window78(&d,heights[i/2],i%2,7800+i*200);
        if (rc<0) { ok=0; goto exit78; }
        ok&=rc;
    }
    if (!close_display(&d) || !release(&inputs78)) ok=0;
exit78:
    LOG("78 %s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
