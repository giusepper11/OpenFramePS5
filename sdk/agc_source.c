/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc_source.h>
#include <string.h>

#ifdef OF_TEST_BRIDGE
/* Host fault injection between the first and second submission. */
int mock_submit(unsigned slot,uint64_t sequence,int ready);
#define of_agc_submit_frame mock_submit
#endif

static struct {
    of_frame_source *source;
    uint64_t address[2], layout, view, last, time;
    unsigned slot;
    int pair, seeded, fault;
} stream;

static void retire(void)
{
    if (stream.pair) of_source_finish(stream.source,0);
    else of_source_reset(stream.source);
    stream.pair=stream.seeded=0;
    stream.last=stream.time=0;
}

int of_bridge_close(void)
{
    if (!stream.source) return OF_AGC_INVALID;
    if (stream.fault==OF_AGC_IN_FLIGHT) return stream.fault;
    int rc=of_agc_shutdown();
    if (rc) return stream.fault=rc;
    retire();
    of_source_destroy(&stream.source);
    memset(&stream,0,sizeof stream);
    return OF_AGC_OK;
}

int of_bridge_open(const of_source_config *source,const of_agc_config *config,
                   const of_agc_surface slots[3],uint64_t layout)
{
    static const of_agc_profile profile={1920,1080,33,OF_AGC_SDR8,OF_AGC_SDR8,
        OF_AGC_BT709,OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
    if (!slots || !layout || stream.source) return OF_AGC_INVALID;
    of_source_status status=of_source_create(source,&stream.source);
    if (status!=OF_SOURCE_OK)
        return status==OF_SOURCE_UNAVAILABLE?OF_AGC_FAILED:OF_AGC_INVALID;
    int rc=of_agc_initialize_profile(config,&profile);
    if (rc) {
        of_source_destroy(&stream.source);
        return rc;
    }
    for (unsigned i=0;i<3;i++) {
        rc=of_agc_register_surface(i,slots+i);
        if (rc) {
            int close_rc=of_bridge_close();
            return close_rc?close_rc:rc;
        }
    }
    stream.view=source->view;
    stream.layout=layout;
    for (unsigned i=0;i<2;i++) stream.address[i]=slots[i].address;
    return OF_AGC_OK;
}

int of_bridge_reset(void)
{
    if (!stream.source) return OF_AGC_INVALID;
    if (stream.fault) return stream.fault;
    int rc=of_agc_enable(1);
    if (rc) return stream.fault=rc;
    retire();
    return OF_AGC_OK;
}

of_source_status of_bridge_offer(const of_completed_color *f)
{
    if (!stream.source || stream.fault) return OF_SOURCE_UNAVAILABLE;
    if (stream.pair) return OF_SOURCE_BUSY;
    if (!f || f->size<sizeof *f || f->version!=OF_SOURCE_VERSION ||
        !f->id || f->view!=stream.view) return OF_SOURCE_INVALID;
    if (f->width!=1920 || f->height!=1080 || f->format!=OF_COLOR_RGBA8 ||
        f->transfer!=OF_COLOR_SRGB || f->layout!=stream.layout) return OF_SOURCE_UNSUPPORTED;
    unsigned slot=(uintptr_t)f->surface==stream.address[1];
    if ((uintptr_t)f->surface!=stream.address[slot]) return OF_SOURCE_INVALID;
    if (stream.last) {
        if (f->id<=stream.last || f->timestamp_us<=stream.time) return OF_SOURCE_INVALID;
        if (f->id!=stream.last+1 && of_bridge_reset()) return OF_SOURCE_UNAVAILABLE;
    }
    of_color_pair pair;
    of_source_status status=of_source_offer(stream.source,f,&pair);
    if (status==OF_SOURCE_WARMUP || status==OF_SOURCE_PAIR) {
        stream.slot=slot;
        stream.last=f->id;
        stream.time=f->timestamp_us;
        stream.pair=status==OF_SOURCE_PAIR;
    }
    return status;
}

int of_bridge_generate(void)
{
    if (stream.fault) return stream.fault;
    if (!stream.pair) return OF_AGC_INVALID;
    int rc=stream.seeded?0:of_agc_submit_frame(1-stream.slot,stream.last-1,1);
    if (!rc) rc=of_agc_submit_frame(stream.slot,stream.last,1);
    if (!rc) rc=of_agc_generate_frame(1);
    if (rc==OF_AGC_BYPASS) {
        int reset=of_bridge_reset();
        return reset?reset:rc;
    }
    if (rc) return stream.fault=rc;
    of_source_finish(stream.source,1);
    stream.seeded=1;
    stream.pair=0;
    return OF_AGC_OK;
}
