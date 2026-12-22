/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_H
#define OPENFRAME_AGC_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define OF_AGC_ABI 1u
enum of_agc_layout {
    OF_AGC_LINEAR_FP16, OF_AGC_RX_PQ10, OF_AGC_RX_FP16, OF_AGC_SDR8
};
enum of_agc_result {
    OF_AGC_OK, OF_AGC_INVALID, OF_AGC_FAILED, OF_AGC_IN_FLIGHT, OF_AGC_BYPASS
};
typedef struct {
    uint64_t address, bytes;
    unsigned width, height, pitch_bytes;
    enum of_agc_layout layout;
} of_agc_surface;
typedef struct {
    uint64_t fixed_bytes, work_bytes, command_bytes, pairs, seeds;
} of_agc_stats;

/* Optional caller allocator. Return disjoint CPU/GPU identity mappings,
 * 2 MiB aligned, honoring memory_type and the high bits of nonzero hints.
 * Return NULL on failure. Release only after all GPU work has completed. */
typedef struct {
    unsigned abi;
    uint64_t budget;
    void *user;
    void *(*allocate)(void *user,uint64_t bytes,int memory_type,void *hint);
    void (*release)(void *user,void *address,uint64_t bytes);
} of_agc_config;

/* Single serialized caller. Initialize AGC first. Inputs 0 and 1 are
 * completed BT.2020 RGBA16F (80 nits/unit). Output 2 is tiled PQ10.
 * RX means 64 KiB R_X, uncompressed, no extra swizzle, zero pitch field.
 * Register all three before submitting the first frame. */
int of_agc_initialize(const of_agc_config *config);
int of_agc_register_surface(unsigned slot,const of_agc_surface *surface);
int of_agc_enable(int enabled);
/* A successful submit borrows this slot until the next generation returns.
 * Keep the newer input until the following generation or reset. */
int of_agc_submit_frame(unsigned slot,uint64_t sequence,int ready);
/* Synchronous X2 midpoint. On BYPASS present the real frame and restart
 * history. On IN_FLIGHT retain all allocations until process teardown. */
int of_agc_generate_frame(int output_retired);
of_agc_stats of_agc_get_stats(void);
int of_agc_shutdown(void);

#ifdef __cplusplus
}
#endif
#endif
