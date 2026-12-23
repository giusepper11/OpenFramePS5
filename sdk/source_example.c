/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc_source.h>

/* The renderer owns the access callbacks, profile validation and display.
 * If the midpoint is busy, wait outside this function until the deadline
 * or reset the pair. Keep the real path available in both cases. */
int example_source_open(const of_source_config *producer,
                        const of_agc_surface slots[3],uint64_t layout)
{
    of_agc_profile p={1920,1080,33,OF_AGC_SDR8,OF_AGC_SDR8,
                      OF_AGC_BT709,OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
    of_agc_requirements r;
    int rc=of_agc_query(&p,&r);
    if (rc) return rc;
    of_agc_config config={.abi=OF_AGC_ABI,.budget=r.peak_bytes};
    return of_bridge_open(producer,&config,slots,layout);
}

/* Call once after OF_SOURCE_PAIR. Only OK makes the midpoint usable.
 * An expired deadline abandons the pair and requests fresh history. */
int example_source_pair(int retired)
{
    if (retired) return of_bridge_generate();
    int rc=of_bridge_reset();
    return rc?rc:OF_AGC_BYPASS;
}
