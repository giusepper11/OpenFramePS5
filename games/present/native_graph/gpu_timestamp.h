/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_GPU_TIMESTAMP_H
#define OPENFRAME_AGC_GPU_TIMESTAMP_H
#include "ng_gpu.h"

enum { AGC_STAMP_WORDS=NG_DONE_WORDS, AGC_GPU_TICKS_PER_US=100 };

/* PS5_Vulkan 7f492b4c driver/ps5vk_query.c and docs/M5_PHASE_C.md,
 * V0-query pid 143. BOTTOM_OF_PIPE_TS with write confirmation. Use
 * the completion event's framing and cache controls. */
static inline void agc_emit_timestamp(struct ng_words *stream,uint64_t address)
{
    uint32_t *start=stream->at;
    ng_emit_done(stream,address,0);
    if (!stream->overflow) start[2]=UINT32_C(0x63000000);
}

static inline uint64_t agc_timestamp_delta(uint64_t start,uint64_t end)
{
    /* Cleared slots, reversed stamps and spans wider than the host wait
     * limit provide no usable timing sample. */
    if (!start || end<=start || end-start>UINT64_C(5000000)*AGC_GPU_TICKS_PER_US) return 0;
    return end-start;
}
#endif
