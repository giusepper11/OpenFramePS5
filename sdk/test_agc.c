/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mock backend. No real addresses, GPU or proprietary pack. */
#include "contract66.h"
#include <stdio.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"failed line %d\n",__LINE__); return 1; } } while (0)
static int result;
#ifdef OF_TEST_BRIDGE
int test_bridge(void);
of66_pair observed;
void mock_result(int rc) { result=rc; }
#endif
static of_agc_stats stats;
int of66_configure(const of_agc_config *c,const of_agc_profile *p)
{
    (void)p;
    return c->budget?OF66_OK:OF66_INVALID;
}
int of66_requirements(const of_agc_profile *p,of_agc_requirements *r)
{
    r->fixed_bytes=r->command_bytes=2097152;
    unsigned work=p->height==1080?10u:p->height==1440?14u:28u;
    if (p->flow==50) work=16;
    r->work_bytes=work*1048576u;
    return OF66_OK;
}
of_agc_telemetry of66_telemetry(void) { return (of_agc_telemetry){0}; }
int of66_external(const of66_surface *s) { return s->address>=0x10000000; }
int of66_reset(void) { return 0; }
int of66_close(void) { stats=(of_agc_stats){0}; return 0; }
of66_stats of66_memory(void) { return stats; }
int of66_process(const of66_pair *p)
{
#ifdef OF_TEST_BRIDGE
    observed=*p;
#endif
    if (!pair66(p)) return OF66_INVALID;
    if (!result) ++stats.pairs;
    return result;
}

static int queries(void)
{
    for (unsigned h=1080;h<=2160;h=h==1080?1440:h+720) {
        for (int mode=0;mode<3;mode++) for (unsigned flow=33;flow<=50;flow+=17) {
            of_agc_profile p={h*16/9,h,33,OF_AGC_SDR8,OF_AGC_SDR8,OF_AGC_BT709,
                              OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
            if (mode) {
                p.input=mode==1?OF_AGC_LINEAR_FP16:OF_AGC_RX_FP16;
                p.output=OF_AGC_RX_PQ10;
                p.primaries=OF_AGC_BT2020;
                p.input_transfer=OF_AGC_LINEAR;
                p.output_transfer=OF_AGC_PQ;
            }
            of_agc_requirements r;
            p.flow=flow;
            if (flow==50 && (h!=1080 || mode)) {
                CHECK(of_agc_query(&p,&r)==OF_AGC_BYPASS && !r.peak_bytes);
                continue;
            }
            CHECK(!of_agc_query(&p,&r));
            if (flow==50) CHECK(r.peak_bytes==20u*1048576);
            else CHECK(r.peak_bytes==(h==1080?14u:h==1440?18u:32u)*1048576);
            CHECK(r.output_bytes==(h==1080?135:h==1440?240:510)*65536u);
            CHECK(r.input_bytes==(mode==1?p.width*h*8u:mode==2?
                  (h==1080?255:h==1440?460:1020)*65536u:r.output_bytes));
            CHECK(!r.output_pitch && r.input_pitch==(mode==1?p.width*8u:0));
            CHECK(r.surface_alignment==65536 && r.allocation_alignment==2097152);
            CHECK(r.peak_bytes && r.peak_bytes==r.fixed_bytes+r.work_bytes+r.command_bytes);
            of_agc_config c={.abi=OF_AGC_ABI,.budget=r.peak_bytes-1};
            CHECK(of_agc_initialize_profile(&c,&p)==OF_AGC_INVALID);
            ++c.budget;
            CHECK(!of_agc_initialize_profile(&c,&p));
            of_agc_surface wrong={0x10000000,67108864,p.width,h,0,
                                  mode?OF_AGC_SDR8:OF_AGC_RX_FP16};
            CHECK(of_agc_register_surface(0,&wrong)==OF_AGC_BYPASS);
            CHECK(of_agc_get_telemetry().bypasses==1);
            if (flow==50) {
                of_agc_profile other=p;
                other.flow=33;
                CHECK(!of_agc_query(&other,&r));
                CHECK(r.peak_bytes==14u*1048576);
                of_agc_surface s={0x10000000,r.input_bytes,p.width,h,0,p.input};
                for (unsigned slot=0;slot<3;slot++) {
                    CHECK(!of_agc_register_surface(slot,&s));
                    s.address+=0x1000000;
                }
                for (unsigned pass=0;pass<2;pass++) {
                    CHECK(!of_agc_enable(1));
                    CHECK(!of_agc_submit_frame(0,0,1));
                    CHECK(!of_agc_submit_frame(1,1,1));
                    CHECK(!of_agc_generate_frame(1));
                }
                CHECK(of_agc_get_stats().pairs==2);
            }
            CHECK(!of_agc_shutdown());
#define REJECT(field,value) do { of_agc_profile q=p; q.field=value; \
    CHECK(of_agc_query(&q,&r)==OF_AGC_BYPASS && !r.peak_bytes); } while (0)
            REJECT(flow,25);
            REJECT(width,1280);
            REJECT(range,OF_AGC_LIMITED);
            REJECT(input_transfer,OF_AGC_PQ);
            REJECT(output_transfer,OF_AGC_LINEAR);
            REJECT(primaries,mode?OF_AGC_BT709:OF_AGC_BT2020);
            REJECT(output,OF_AGC_RX_FP16);
#undef REJECT
        }
    }
    return 0;
}

static int profiles(void)
{
    /* Minimum counts of 64 KiB tiles, including the last partial row. */
    static const unsigned sizes[][4]={
        {1920,1080,135,255}, {2560,1440,240,460}, {3840,2160,510,1020}
    };
    of_agc_config config={.abi=OF_AGC_ABI,.budget=40000000};
    CHECK(!of_agc_initialize(&config));
    for (unsigned i=0;i<3;i++) for (unsigned mode=0;mode<3;mode++) {
        const unsigned *size=sizes[i];
        unsigned w=size[0], h=size[1], bytes=size[2]*65536u;
        of_agc_surface out={0x18000000,bytes,w,h,0,mode?OF_AGC_RX_PQ10:OF_AGC_SDR8};
        of_agc_surface a={0x10000000,bytes,w,h,0,OF_AGC_SDR8};
        if (mode==1) {
            a.layout=OF_AGC_LINEAR_FP16;
            a.pitch_bytes=w*8;
            a.bytes=a.pitch_bytes*h;
        } else if (mode==2) {
            a.layout=OF_AGC_RX_FP16;
            a.bytes=size[3]*65536u;
        }
        of_agc_surface b=a;
        b.address=0x14000000;
        CHECK(!of_agc_clear_surfaces());
        CHECK(of_agc_submit_frame(0,0,1)==OF_AGC_BYPASS);
        of_agc_surface bad=a;
        --bad.bytes;
        CHECK(of_agc_register_surface(0,&bad)==OF_AGC_INVALID);
        bad=a;
        ++bad.pitch_bytes;
        CHECK(of_agc_register_surface(0,&bad)==OF_AGC_INVALID);
        CHECK(!of_agc_register_surface(0,&a));
        CHECK(!of_agc_register_surface(1,&b));
        bad=out;
        --bad.bytes;
        CHECK(of_agc_register_surface(2,&bad)==OF_AGC_INVALID);
        bad=out;
        bad.layout=mode?OF_AGC_SDR8:OF_AGC_RX_PQ10;
        CHECK(of_agc_register_surface(2,&bad)==OF_AGC_INVALID);
        bad=out;
        bad.width=sizes[(i+1)%3][0];
        bad.height=sizes[(i+1)%3][1];
        bad.bytes=33554432;
        CHECK(of_agc_register_surface(2,&bad)==OF_AGC_INVALID);
        CHECK(!of_agc_register_surface(2,&out));
        CHECK(!of_agc_submit_frame(0,0,1));
        CHECK(!of_agc_submit_frame(1,1,1));
        CHECK(!of_agc_generate_frame(1));
    }
    CHECK(of_agc_get_stats().pairs==9);
    CHECK(!of_agc_shutdown());
    return 0;
}

#ifdef OF_TEST_BRIDGE
int main(int argc,char **argv)
{
    (void)argv;
    if (argc==2) return test_bridge();
#else
int main(void)
{
#endif
    of_agc_config config={.abi=OF_AGC_ABI};
    CHECK(!queries());
    CHECK(!profiles());
    CHECK(of_agc_initialize(NULL)==OF_AGC_INVALID);
    CHECK(of_agc_initialize(&config)==OF_AGC_INVALID);
    config.budget=40000000;
    for (unsigned tiled=0;tiled<=1;tiled++) {
        CHECK(!of_agc_initialize(&config));
        CHECK(of_agc_initialize(&config)==OF_AGC_INVALID);
        of_agc_surface a={0x10000000,67108864,3840,2160,tiled?0:30720,
                          tiled?OF_AGC_RX_FP16:OF_AGC_LINEAR_FP16};
        of_agc_surface b=a;
        b.address+=a.bytes;
        of_agc_surface out={0x18000000,33554432,3840,2160,0,OF_AGC_RX_PQ10};
        of_agc_surface bad=a;
        bad.width=1920;
        CHECK(of_agc_register_surface(0,&bad)==OF_AGC_BYPASS);
        bad=a;
        bad.bytes=(tiled?30u*34*65536:3840u*2160*8)-1;
        CHECK(of_agc_register_surface(0,&bad)==OF_AGC_INVALID);
        bad=a;
        bad.address=65536;
        CHECK(of_agc_register_surface(0,&bad)==OF_AGC_INVALID);
        CHECK(!of_agc_register_surface(0,&a));
        CHECK(of_agc_register_surface(1,&a)==OF_AGC_INVALID);
        CHECK(!of_agc_register_surface(1,&b));
        CHECK(!of_agc_register_surface(2,&out));
        CHECK(!of_agc_enable(0));
        CHECK(of_agc_submit_frame(0,0,1)==OF_AGC_BYPASS);
        CHECK(!of_agc_enable(1));
        CHECK(!of_agc_submit_frame(0,0,1));
        CHECK(of_agc_submit_frame(1,2,1)==OF_AGC_BYPASS);
        CHECK(!of_agc_submit_frame(0,0,1));
        CHECK(!of_agc_submit_frame(1,1,1));
        CHECK(of_agc_generate_frame(0)==OF_AGC_BYPASS);
        CHECK(!of_agc_submit_frame(0,0,1));
        for (unsigned i=1;i<=120;i++) {
            CHECK(!of_agc_submit_frame(i%2,i,1));
            CHECK(of_agc_register_surface(0,&a)==OF_AGC_INVALID);
            CHECK(!of_agc_generate_frame(1));
        }
        CHECK(of_agc_get_stats().pairs==120);
        if (!tiled) CHECK(!of_agc_shutdown());
    }
    result=OF66_IN_FLIGHT;
    CHECK(!of_agc_submit_frame(1,121,1));
    CHECK(of_agc_generate_frame(1)==OF_AGC_IN_FLIGHT);
    CHECK(of_agc_shutdown()==OF_AGC_IN_FLIGHT && of_agc_enable(1)==OF_AGC_IN_FLIGHT);
    puts("Synthetic AGC SDK lifecycle and borrowed surfaces passed");
    return 0;
}
