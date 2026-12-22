/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "openframe/agc.h"
#include "contract66.h"
#include <string.h>

static struct {
    int active, enabled, poisoned;
    unsigned mask, count, first;
    uint64_t sequence;
    of_agc_surface slots[3];
} sdk;

int of_agc_initialize(const of_agc_config *c)
{
    if (sdk.active || !c || c->abi!=OF_AGC_ABI || !!c->allocate!=!!c->release)
        return OF_AGC_INVALID;
    int result=of66_configure(c);
    if (result) return result;
    sdk.active=sdk.enabled=1;
    return OF_AGC_OK;
}

int of_agc_enable(int enabled)
{
    if (sdk.poisoned) return OF_AGC_IN_FLIGHT;
    if (!sdk.active || (enabled!=0 && enabled!=1)) return OF_AGC_INVALID;
    int rc=of66_reset();
    if (!rc) {
        sdk.count=0;
        sdk.enabled=enabled;
    }
    return rc;
}

static int bypass(void)
{
    int rc=of_agc_enable(sdk.enabled);
    return rc?rc:OF_AGC_BYPASS;
}

int of_agc_register_surface(unsigned slot,const of_agc_surface *s)
{
    if (sdk.poisoned) return OF_AGC_IN_FLIGHT;
    if (!sdk.active || sdk.count || slot>2 || !s) return OF_AGC_INVALID;
    sdk.mask&=~(1u<<slot);
    if (s->width!=3840 || s->height!=2160 || s->layout==OF_AGC_SDR8)
        return OF_AGC_BYPASS;
    if ((slot==2 ? s->layout!=OF_AGC_RX_PQ10 :
         s->layout!=OF_AGC_LINEAR_FP16 && s->layout!=OF_AGC_RX_FP16) ||
        !valid66(s,s->layout) || !of66_external(s)) return OF_AGC_INVALID;
    for (unsigned i=0;i<3;i++) if (sdk.mask&(1u<<i)) {
        if (!disjoint66(s,sdk.slots+i)) return OF_AGC_INVALID;
        if (slot<2 && i<2 && s->layout!=sdk.slots[i].layout) return OF_AGC_INVALID;
    }
    sdk.slots[slot]=*s;
    sdk.mask|=1u<<slot;
    return OF_AGC_OK;
}

int of_agc_submit_frame(unsigned slot,uint64_t sequence,int ready)
{
    if (sdk.poisoned) return OF_AGC_IN_FLIGHT;
    if (!sdk.active || slot>1 || sdk.count==2) return OF_AGC_INVALID;
    if (!sdk.enabled || sdk.mask!=7 || !ready) return bypass();
    if (sdk.count && (slot==sdk.first || sdk.sequence==UINT64_MAX ||
                      sequence!=sdk.sequence+1)) return bypass();
    if (!sdk.count) {
        sdk.first=slot;
        sdk.sequence=sequence;
    }
    ++sdk.count;
    return OF_AGC_OK;
}

int of_agc_generate_frame(int retired)
{
    if (sdk.poisoned) return OF_AGC_IN_FLIGHT;
    if (!sdk.active || sdk.count!=2) return OF_AGC_INVALID;
    if (!retired) return bypass();
    of66_pair p={sdk.slots[sdk.first],sdk.slots[1-sdk.first],sdk.slots[2],
                 1,sdk.sequence,1,1,1};
    int rc=of66_process(&p);
    if (rc==OF66_IN_FLIGHT) sdk.poisoned=1;
    if (!rc) {
        sdk.first=1-sdk.first;
        ++sdk.sequence;
        sdk.count=1;
    }
    return rc;
}

of_agc_stats of_agc_get_stats(void) { return of66_memory(); }

int of_agc_shutdown(void)
{
    if (sdk.poisoned) return OF_AGC_IN_FLIGHT;
    if (!sdk.active) return OF_AGC_INVALID;
    int rc=of66_close();
    if (!rc) memset(&sdk,0,sizeof sdk);
    return rc;
}
