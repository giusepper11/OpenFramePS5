/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mock backend. No real addresses, GPU or proprietary pack. */
#include "contract66.h"
#include <stdio.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"failed line %d\n",__LINE__); return 1; } } while (0)
static int result;
static of_agc_stats stats;
int of66_configure(const of_agc_config *c) { return c->budget?OF66_OK:OF66_INVALID; }
int of66_external(const of66_surface *s) { return s->address>=0x10000000; }
int of66_reset(void) { return 0; }
int of66_close(void) { stats=(of_agc_stats){0}; return 0; }
of66_stats of66_memory(void) { return stats; }
int of66_process(const of66_pair *p)
{
    if (!pair66(p)) return OF66_INVALID;
    if (!result) ++stats.pairs;
    return result;
}

int main(void)
{
    of_agc_config config={.abi=OF_AGC_ABI};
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
        bad.layout=OF_AGC_SDR8;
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
