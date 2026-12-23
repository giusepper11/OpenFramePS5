/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_RUNTIME66_H
#define OPENFRAME_AGC_RUNTIME66_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
/* Single caller, one synchronous stream. The caller initializes AGC, owns
 * all surfaces and keeps them GPU-visible through successful completion.
 * RGB is BT.2020. One linear unit is 80 cd/m2. PQ is full range. */
#ifdef LAB_SDK72
#include <openframe/agc.h>
#define of66_layout of_agc_layout
#define OF66_LINEAR_RGBA16F OF_AGC_LINEAR_FP16
#define OF66_TILED_64KB_RX_PQ10 OF_AGC_RX_PQ10
typedef of_agc_surface of66_surface;
typedef of_agc_stats of66_stats;
int of66_configure(const of_agc_config *,const of_agc_profile *);
int of66_requirements(const of_agc_profile *,of_agc_requirements *);
of_agc_telemetry of66_telemetry(void);
int of66_external(const of66_surface *);
#else
enum of66_layout { OF66_LINEAR_RGBA16F, OF66_TILED_64KB_RX_PQ10 };
typedef struct {
    uint64_t address, bytes;
    unsigned width, height, pitch_bytes;
    enum of66_layout layout;
} of66_surface;
#endif

typedef struct {
    of66_surface older, newer, output;
    uint64_t session, sequence; /* older frame id, newer is sequence + 1 */
    int older_ready, newer_ready, output_retired;
} of66_pair;

#ifndef LAB_SDK72
typedef struct {
    uint64_t fixed_bytes, work_bytes, command_bytes, pairs, seeds;
} of66_stats;
#endif

enum of66_result { OF66_OK, OF66_INVALID, OF66_FAILED, OF66_IN_FLIGHT };
/* A failed or uncertain submit poisons the runtime. In that case retain
 * all resources until process teardown. Never recycle a borrowed surface. */
int of66_open(uint64_t budget_bytes);
int of66_process(const of66_pair *pair);
int of66_reset(void);
int of66_close(void);
of66_stats of66_memory(void);

#ifdef __cplusplus
}
#endif
#endif
