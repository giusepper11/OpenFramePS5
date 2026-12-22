/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_AGC_TIMING_H
#define OPENFRAME_AGC_TIMING_H
#include <stdint.h>

/* One presenter thread. CPU elapsed microseconds, including scheduler time. */
enum agc_step { VK_PREP, VK_IN, AGC_RECORD, AGC_CACHE, AGC_SEND, AGC_WAIT,
                VK_FINISH, VK_OUT, AGC_STEPS };
struct agc_sample {
    uint64_t start;
#ifdef LAB_AGC_V3
    uint64_t gpu_ticks;
    unsigned dispatches,barriers,flushes,words;
#endif
    uint32_t us[AGC_STEPS];
};
extern struct agc_sample agc_time;
extern uint64_t sceKernelGetProcessTime(void);
static inline void agc_mark(enum agc_step step)
{
    uint64_t now=sceKernelGetProcessTime();
    agc_time.us[step]+=(uint32_t)(now-agc_time.start);
    agc_time.start=now;
}
#endif
