/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_H
#define OPENFRAME_AGC_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define OF_AGC_ABI 1u
#define OF_AGC_VERSION "0.4.0"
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

enum of_agc_primaries { OF_AGC_BT709, OF_AGC_BT2020 };
enum of_agc_transfer { OF_AGC_SRGB, OF_AGC_LINEAR, OF_AGC_PQ };
enum of_agc_range { OF_AGC_FULL, OF_AGC_LIMITED };
typedef struct {
    unsigned width, height, flow; /* 33 for all profiles, 50 also for 1080p SDR */
    enum of_agc_layout input, output;
    enum of_agc_primaries primaries;
    enum of_agc_transfer input_transfer, output_transfer;
    enum of_agc_range range;
} of_agc_profile;

typedef struct {
    uint64_t input_bytes, output_bytes; /* per surface, including tile padding */
    unsigned input_pitch, output_pitch, surface_alignment, allocation_alignment;
    uint64_t fixed_bytes, work_bytes, command_bytes, peak_bytes;
} of_agc_requirements;

typedef struct {
    /* Last completed pair. Zero means unavailable or no seed on this pair. */
    uint64_t sequence, seed_ns, real_ns, added_ns, generation_ns;
    uint64_t allocations, bypasses;
} of_agc_telemetry;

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
 * completed images. HDR uses BT.2020 RGBA16F (80 nits/unit) and tiled
 * PQ10 output 2. SDR uses tiled RGBA8 UNORM (OF_AGC_SDR8) in all slots.
 * Match all extents at 1920x1080, 2560x1440 or 3840x2160.
 * RX means 64 KiB R_X, uncompressed, no extra swizzle, zero pitch field.
 * Register all three before submitting the first frame. */
/* Serialized, allocation-free. Unsupported profiles return BYPASS.
 * Profile sessions reserve only the queried bytes. Reopen to change profile. */
int of_agc_query(const of_agc_profile *profile,of_agc_requirements *out);
int of_agc_initialize_profile(const of_agc_config *config,const of_agc_profile *profile);
of_agc_telemetry of_agc_get_telemetry(void);
/* Flexible session with a UHD reserve for switching profiles. */
int of_agc_initialize(const of_agc_config *config);
int of_agc_register_surface(unsigned slot,const of_agc_surface *surface);
int of_agc_enable(int enabled);
/* Drop history and all registrations before changing profiles. */
int of_agc_clear_surfaces(void);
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
