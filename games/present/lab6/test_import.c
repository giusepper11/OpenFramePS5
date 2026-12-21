#include "bridge.h"
#include "gpu.h"
#include "ngp.h"
#ifndef LAB_GPU7
#include "avenue.h"
#endif
#include "../display_pattern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)
static uint32_t reference[LAB_W*LAB_H];
#ifdef LAB_VISUAL33
static int preview(unsigned clip)
{
    const char *dir=getenv("OF_PREVIEW_DIR");
    if (!dir) return 1;
    char path[4096];
    int n=snprintf(path,sizeof path,"%s/mid%u.bgra",dir,clip);
    if (n<0 || (size_t)n>=sizeof path) return 0;
    const uint32_t *pixels=ngp_pixels();
    if (!pixels) return 0;
    FILE *file=fopen(path,"wbx");
    if (!file) return 0;
    int ok=fwrite(pixels,BR_BYTES,1,file)==1;
    return !fclose(file) && ok;
}
#endif

int main(int argc,char **argv)
{
    void *out=NULL;
#ifdef LAB_UHD31
    VkDevice device=(VkDevice)(uintptr_t)1;
    struct radv_resource color={.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .buffer=(VkBuffer)(uintptr_t)1,.size=3840*2160*4};
    struct final_surface full={device,&color,1,1,3840,2160,15360,VK_FORMAT_B8G8R8A8_SRGB,1};
    struct final_surface small={device,&color,1,0,1920,1080,7680,VK_FORMAT_B8G8R8A8_SRGB,1};
    CHECK(ngp_usable(&full,device) && ngp_usable(&small,device));
    CHECK(!ngp_adjacent(&small,&full) && !ngp_usable(&full,VK_NULL_HANDLE));
    --color.size;
    CHECK(!ngp_usable(&full,device) && ngp_usable(&small,device));
    ++color.size;
    full.pitch+=4;
    CHECK(!ngp_usable(&full,device));
    full.pitch-=4;
    full.ready=0;
    CHECK(!ngp_usable(&full,device));
#endif
    CHECK(argc==3 && !posix_memalign(&out,2097152,2*BR_STRIDE));
    CHECK(!gpu_open() && bridge_connect()==atoi(argv[1]));
    char *pages=bridge_pages();
    CHECK(pages && !bridge_finish() && !bridge_receive(1,reference));
    CHECK(gpu_import_history(pages+1,BR_STRIDE));
    if (atoi(argv[2])) {
        CHECK(!gpu_import_history(pages,BR_STRIDE));
        CHECK(gpu_import_history(pages,BR_STRIDE));
    }
    CHECK(!gpu_attach(out,BR_STRIDE,2));
#ifdef LAB_VISUAL33
    visual33_stats score={0};
    CHECK(!replay_load(4) && replay_load(2));
#elif defined(LAB_REPLAY32)
    CHECK(!replay_load(2) && replay_load(0));
#endif
#ifdef LAB_BENCH9
    CHECK(viewer_bytes(1)>=viewer_bytes(0) && viewer_bytes(0) && graph_bytes() && probe_bytes());
#ifdef LAB_DISPLAY25
    CHECK(!bridge_extent(1280,900) && bridge_extent(1280,720));
#endif
    CHECK(!bridge_phase(0,0) && bridge_phase(1,0) && !bridge_phase(1,0));
    for (unsigned i=0;i<=1;i++) {
        CHECK(!gpu_source(0,i));
        lab_frame real={.kind=REAL,.a=i,.b=i,.slot=i};
        CHECK(!gpu_render(&real));
        CHECK(lab_check((uint32_t *)((char *)out+i*BR_STRIDE),&real,0));
#ifdef LAB_REPLAY32
        CHECK(gpu_summary()[0]==replay_grid(i));
#endif
    }
#ifdef LAB_RECOVERY13
#ifdef LAB_GEN20
    of_generation *stream=gpu_generation();
#endif
#ifdef LAB_CAPTURE23
    bridge_application(22);
#endif
#ifdef LAB_DISPLAY25
    CHECK(bridge_extent(1600,900) && ngp_flow(50));
#endif
#ifdef LAB_X2_28
    CHECK(!gpu_correction(4) && ngp_multiplier(2));
    for (unsigned mode=0;mode<=3;mode++) {
        CHECK(gpu_correction(mode) && fraction_begin(2,12));
        CHECK(bridge_finish() && bridge_phase(1,0));
        CHECK(!gpu_source(0,0) && !gpu_source(0,1));
        lab_frame mid={.kind=MID,.a=0,.b=1,.slot=0};
        CHECK(!gpu_render(&mid));
        const uint32_t *raw=ngp_pixels(),*pixels=out;
        CHECK(raw);
        unsigned changes=0;
        for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
            uint32_t p=pixels[display_tile(x,y,LAB_COLS)];
            CHECK((p>>24)==255);
            if (p!=raw[y*LAB_W+x]) ++changes;
            if (mode && y==500 && x>=352 && x<364) CHECK(p==0xffe05028u);
        }
        CHECK(mode?changes>0:!changes);
        fraction_stats stats={0};
        CHECK(fraction_score(&stats,1,1,out,gpu_summary()[0]));
        CHECK(stats.samples==16080 && stats.covered==30 && stats.revealed==30);
    }
    CHECK(gpu_correction(0));
#elif defined(LAB_MULTI26)
    CHECK(!ngp_multiplier(1) && !ngp_multiplier(5));
    for (unsigned factor=3;factor<=4;factor++) {
        CHECK(ngp_multiplier(factor));
#ifdef LAB_REFERENCE27
        fraction_stats stats[3]={0};
        CHECK(!fraction_begin(5,12) && !fraction_begin(factor,13));
        CHECK(fraction_begin(factor,factor==3?12:48));
#endif
        CHECK(bridge_finish() && bridge_phase(3,0));
        for (unsigned id=0;id<=3;id++) {
            CHECK(!gpu_source(0,id));
            if (!id) continue;
            unsigned sig[3]={0};
            lab_frame added={.kind=MID,.a=id-1,.b=id,.slot=0};
            for (unsigned j=0;j<factor-1;j++) {
                CHECK(!gpu_render(&added) && lab_check(out,&added,0) && lab_distinct());
                sig[j]=lab_signature(out);
#ifdef LAB_REFERENCE27
                CHECK(!fraction_score(stats+j,id,j+1,out,sig[j]^1));
                CHECK(fraction_score(stats+j,id,j+1,out,sig[j]));
                CHECK(stats[j].samples==16080*id && stats[j].error && stats[j].blend);
                CHECK(stats[j].covered && stats[j].covered==stats[j].revealed);
#endif
                for (unsigned k=0;k<j;k++) CHECK(sig[k]!=sig[j]);
                if (j+2<factor) CHECK(!ngp_multiplier(2));
            }
        }
    }
    CHECK(ngp_multiplier(2));
#ifdef LAB_REFERENCE27
    CHECK(fraction_begin(2,12));
#endif
#endif
    CHECK(bridge_finish() && bridge_phase(3,0));
    for (unsigned id=0;id<=3;id++) {
        CHECK(!gpu_source(0,id));
        if (id==1 || id==3) {
#ifdef LAB_GEN20
            CHECK(of_generation_source(stream,gpu_session(),id,3000)==OF_PACING_X2);
#endif
            lab_frame mid={.kind=MID,.a=id-1,.b=id,.slot=0};
            CHECK(!gpu_render(&mid) && lab_check(out,&mid,0) && lab_distinct());
#ifdef LAB_VISUAL33
            if (id==1) {
                CHECK(!visual33_score(&score,id,out,gpu_summary()[0]^1));
                CHECK(visual33_score(&score,id,out,gpu_summary()[0]));
                CHECK(score.regions[V33_ALL].samples==32400 && preview(0));
            }
#endif
#ifdef LAB_GEN20
            CHECK(of_generation_midpoint(stream,id,7000,16683,16683));
#endif
        }
        lab_frame real={.kind=REAL,.a=id,.b=id,.slot=1};
        CHECK(!gpu_render(&real));
#ifdef LAB_CAPTURE23
        CHECK(gpu_summary()[0]==bridge_grid(id));
#endif
#ifdef LAB_GEN20
        if (id==0 || id==2) CHECK(of_generation_seed(stream,OF_PACING_ADAPTIVE,gpu_session(),id));
        else CHECK(of_generation_real(stream,id));
#endif
    }
#endif
#ifdef LAB_INTEGRATED16
#ifdef LAB_DISPLAY25
    CHECK(bridge_extent(1920,1080) && ngp_flow(25));
#endif
    CHECK(ngp_flow(33));
#ifdef LAB_GPU19
    CHECK(gpu_completed()==2 && gpu_seeded()==2);
#endif
#elif defined(LAB_FLOW14)
    const unsigned profiles[]={50,33,25,50};
    uint64_t baseline=graph_bytes();
    unsigned signatures[4]={0};
    CHECK(!ngp_flow(42));
    for (unsigned k=0;k<4;k++) {
        CHECK(ngp_flow(profiles[k]));
        CHECK(profiles[k]==50?graph_bytes()==baseline:graph_bytes()<baseline);
#ifdef LAB_QUALITY15
        lab_quality quality={0};
        quality_begin(2);
#endif
#endif
#ifdef LAB_CAPTURE23
    CHECK(bridge_captured()==4 && bridge_ticks()==3);
    bridge_application(21);
#endif
#ifdef LAB_VISUAL33
    CHECK(replay_load(3));
    memset(&score,0,sizeof score);
#elif defined(LAB_REPLAY32)
    CHECK(replay_load(1));
#endif
    CHECK(bridge_finish() && bridge_phase(LAB_PAIRS,1));
#if defined(LAB_LATENCY10) && !defined(LAB_FLOW14)
    viewer_lighting(1);
#endif
#endif
    lab_session session={.mode=PACED,.buffers=2,.first_tag=1};
    CHECK(!gpu_source(0,0));
    for (unsigned i=0;i<=LAB_SAMPLES;i++) {
        CHECK(lab_plan(&session,1));
        lab_frame f=session.pending;
        if (f.kind==MID) CHECK(!gpu_source(0,f.b));
#ifdef LAB_GEN20
        if (f.kind==MID) CHECK(of_generation_source(stream,gpu_session(),f.b,3000)==OF_PACING_X2);
#endif
        CHECK(!gpu_render(&f));
        uint32_t *pixels=(uint32_t *)((char *)out+f.slot*BR_STRIDE);
        CHECK(lab_check(pixels,&f,0) && gpu_summary()[0]==lab_signature(pixels));
        const uint32_t *linear;
        if (f.kind==MID) {
            linear=ngp_pixels();
            CHECK(linear && lab_distinct());
#ifdef LAB_VISUAL33
            CHECK(visual33_score(&score,f.b,pixels,gpu_summary()[0]));
            CHECK(score.regions[V33_MAP].samples==f.b*38*22);
            if (f.b==1) CHECK(preview(1));
#endif
#if defined(LAB_FLOW14) && !defined(LAB_INTEGRATED16)
            signatures[k]=lab_signature(pixels);
#ifdef LAB_QUALITY15
            CHECK(quality_score(&quality,f.b,pixels,signatures[k]));
            CHECK(quality.samples==8040*f.b && quality.error && quality.reflected && quality.edges);
#endif
#endif
        } else {
#ifdef LAB_GPU7
#ifdef LAB_RENDERER8
            if (f.a) CHECK(memcmp(reference,pages+(f.a%2)*BR_STRIDE,sizeof reference));
#endif
            memcpy(reference,pages+(f.a%2)*BR_STRIDE,sizeof reference);
#ifdef LAB_REPLAY32
            CHECK(gpu_summary()[0]==replay_grid(f.a));
#endif
#ifndef LAB_RENDERER8
            CHECK(reference[0]==(0xff290000u|f.a));
#endif
#else
            avenue(reference,f.a);
#endif
            linear=reference;
            const uint32_t *history=gpu_history(f.a);
            CHECK(history && !memcmp(reference,history,sizeof reference));
        }
        for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++)
            CHECK(linear[y*LAB_W+x]==pixels[display_tile(x,y,LAB_COLS)]);
        if (LAB_PAIRS==2) CHECK(fwrite(linear,sizeof reference,1,stdout)==1);
        else CHECK(fwrite(gpu_summary(),sizeof(uint32_t),1,stdout)==1);
        CHECK(lab_confirm(&session,f.tag));
#ifdef LAB_GEN20
        if (!i) CHECK(of_generation_seed(stream,OF_PACING_FIXED,gpu_session(),0));
        else if (f.kind==MID) CHECK(of_generation_midpoint(stream,f.b,7000,16683,16683)==7500);
        else CHECK(of_generation_real(stream,f.b));
#endif
    }
#if defined(LAB_FLOW14) && !defined(LAB_INTEGRATED16)
    }
    CHECK(signatures[0]==signatures[3] && signatures[0]!=signatures[1] &&
          signatures[0]!=signatures[2] && signatures[1]!=signatures[2]);
#endif
    gpu_detach();
    gpu_close();
    CHECK(bridge_finish());
    bridge_close();
    free(out);
    return fflush(stdout)!=0;
}
