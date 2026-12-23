/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc.h>

/* The caller initializes AGC and owns three disjoint GPU-visible surfaces.
 * Adapt the budget and allocation callbacks to the platform. */
int example_open(const of_agc_surface surfaces[3])
{
    if (!surfaces) return OF_AGC_INVALID;
    int sdr=surfaces[0].layout==OF_AGC_SDR8;
    const of_agc_profile profile={
        surfaces[0].width,surfaces[0].height,33,surfaces[0].layout,surfaces[2].layout,
        sdr?OF_AGC_BT709:OF_AGC_BT2020,sdr?OF_AGC_SRGB:OF_AGC_LINEAR,
        sdr?OF_AGC_SRGB:OF_AGC_PQ,OF_AGC_FULL
    };
    of_agc_requirements required;
    int rc=of_agc_query(&profile,&required);
    if (rc) return rc;
    const of_agc_config config={.abi=OF_AGC_ABI,.budget=required.peak_bytes};
    rc=of_agc_initialize_profile(&config,&profile);
    if (rc) return rc;
    for (unsigned slot=0;slot<3;slot++) {
        rc=of_agc_register_surface(slot,&surfaces[slot]);
        if (rc) {
            int close_rc=of_agc_shutdown();
            return close_rc?close_rc:rc;
        }
    }
    return OF_AGC_OK;
}

/* Call once per pair after the producer fence. Start with first=1 after
 * opening, resetting or bypassing. The newer slot becomes the next older
 * slot on success. Present output only on OF_AGC_OK. */
int example_pair(unsigned older,uint64_t sequence,int first,int ready,int retired)
{
    if (older>1 || sequence==UINT64_MAX) return OF_AGC_INVALID;
    int rc=first?of_agc_submit_frame(older,sequence,ready):OF_AGC_OK;
    if (!rc) rc=of_agc_submit_frame(1-older,sequence+1,ready);
    return rc?rc:of_agc_generate_frame(retired);
}
