/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "contract66.h"
#include <openframe/agc_source.h>
#include <stdio.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"bridge line %d: %s\n",__LINE__,#e); return 1; } } while (0)
extern of66_pair observed;
void mock_result(int);
static unsigned takes,drops,pending,submits,fail_at;
int mock_submit(unsigned slot,uint64_t sequence,int ready)
{
    if (++submits==fail_at) return OF_AGC_FAILED;
    return of_agc_submit_frame(slot,sequence,ready);
}
static uint64_t events[64];
static of_source_status acquire(void *user,const of_completed_color *f)
{
    (void)user;
    if (pending) return OF_SOURCE_PENDING;
    events[takes+drops]=f->id;
    ++takes;
    return OF_SOURCE_OK;
}
static void release(void *user,const of_completed_color *f)
{
    (void)user;
    events[takes+drops]=1000+f->id;
    ++drops;
}

static of_completed_color frame(unsigned id)
{
    of_completed_color f={OF_SOURCE_VERSION,sizeof f,1,id,id,1920,1080,
        OF_COLOR_RGBA8,OF_COLOR_SRGB,1,(void *)(uintptr_t)(0x10000000+(id%2)*0x1000000)};
    return f;
}

int test_bridge(void)
{
    of_source_config sc={OF_SOURCE_VERSION,sizeof sc,1,NULL,acquire,release};
    of_agc_config c={.abi=1,.budget=14*1048576};
    of_agc_surface slots[3];
    for (unsigned i=0;i<3;i++)
        slots[i]=(of_agc_surface){0x10000000+0x1000000*i,8847360,1920,1080,0,OF_AGC_SDR8};
    slots[2].address=slots[1].address+65536;
    CHECK(of_bridge_open(&sc,&c,slots,1)==OF_AGC_INVALID);
    slots[2].address=0x12000000;
    CHECK(!of_bridge_open(&sc,&c,slots,1));
    of_completed_color a=frame(100),b=frame(101),bad=b;
    CHECK(of_bridge_offer(&a)==OF_SOURCE_WARMUP && !observed.sequence);
    CHECK(of_bridge_offer(&a)==OF_SOURCE_INVALID);
    bad.timestamp_us=99;
    CHECK(of_bridge_offer(&bad)==OF_SOURCE_INVALID);
    bad=b; bad.view=2;
    CHECK(of_bridge_offer(&bad)==OF_SOURCE_INVALID);
    bad=b; bad.surface=a.surface;
    CHECK(of_bridge_offer(&bad)==OF_SOURCE_INVALID);
    bad=b; bad.format=OF_COLOR_BGRA8;
    CHECK(of_bridge_offer(&bad)==OF_SOURCE_UNSUPPORTED);
    bad=b; bad.layout++;
    CHECK(of_bridge_offer(&bad)==OF_SOURCE_UNSUPPORTED);
    pending=1;
    CHECK(of_bridge_offer(&b)==OF_SOURCE_PENDING && takes==1 && !drops);
    pending=0;
    for (unsigned id=101;id<=103;id++) {
        of_completed_color next=frame(id);
        CHECK(of_bridge_offer(&next)==OF_SOURCE_PAIR);
        CHECK(of_bridge_offer(&next)==OF_SOURCE_BUSY && takes==drops+2);
        CHECK(!of_bridge_generate() && observed.sequence==id-1);
        CHECK(observed.older.address==slots[1-id%2].address &&
              observed.newer.address==slots[id%2].address);
        CHECK(takes==drops+1 && events[takes+drops-1]==1000+id-1);
    }
    CHECK(submits==4);
    CHECK(of_agc_get_stats().pairs==3 && !of_agc_get_telemetry().bypasses);
    a=frame(106); b=frame(107);
    CHECK(of_bridge_offer(&a)==OF_SOURCE_WARMUP && events[7]==1103 && events[8]==106);
    CHECK(of_bridge_offer(&b)==OF_SOURCE_PAIR && !of_bridge_reset() && takes==drops);
    CHECK(of_bridge_offer(&a)==OF_SOURCE_WARMUP && of_bridge_offer(&b)==OF_SOURCE_PAIR);
    mock_result(OF_AGC_BYPASS);
    CHECK(of_bridge_generate()==OF_AGC_BYPASS && takes==drops);
    CHECK(!of_bridge_close());
    CHECK(!of_bridge_open(&sc,&c,slots,1));
    CHECK(of_bridge_offer(&a)==OF_SOURCE_WARMUP && of_bridge_offer(&b)==OF_SOURCE_PAIR);
    fail_at=submits+2;
    CHECK(of_bridge_generate()==OF_AGC_FAILED && submits==fail_at);
    CHECK(of_bridge_generate()==OF_AGC_FAILED && submits==fail_at && takes==drops+2);
    CHECK(!of_bridge_close() && takes==drops);
    for (int rc=OF_AGC_INVALID;rc<=OF_AGC_IN_FLIGHT;rc++) {
        CHECK(!of_bridge_open(&sc,&c,slots,1));
        CHECK(of_bridge_offer(&a)==OF_SOURCE_WARMUP && of_bridge_offer(&b)==OF_SOURCE_PAIR);
        mock_result(rc);
        CHECK(of_bridge_generate()==rc && takes==drops+2);
        CHECK(of_bridge_reset()==rc && of_bridge_offer(&a)==OF_SOURCE_UNAVAILABLE);
        if (rc==OF_AGC_IN_FLIGHT) CHECK(of_bridge_close()==rc && takes==drops+2);
        else CHECK(!of_bridge_close() && takes==drops);
    }
    puts("Synthetic source + AGC trace passed, final pair quarantined");
    return 0;
}
