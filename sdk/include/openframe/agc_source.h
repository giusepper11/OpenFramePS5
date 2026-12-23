/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_SOURCE_H
#define OPENFRAME_AGC_SOURCE_H
#include <openframe/agc.h>
#include <openframe/openframe.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Exclusive serialized owner of AGC. The view identifies one output lifetime.
 * The producer certifies opaque full-range sRGB/BT.709, uncompressed R_X
 * tiles and unique physical storage. surface is the registered base address. */
int of_bridge_open(const of_source_config *, const of_agc_config *,
                   const of_agc_surface slots[3], uint64_t layout);
of_source_status of_bridge_offer(const of_completed_color *);
/* Call only after PAIR and midpoint retirement. No further offers until
 * generation or reset. On failure close unless BYPASS or IN_FLIGHT. */
int of_bridge_generate(void);
int of_bridge_reset(void);
int of_bridge_close(void);
#ifdef __cplusplus
}
#endif
#endif
