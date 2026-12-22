/* SPDX-License-Identifier: GPL-3.0-or-later */
static struct native_recorder recorder;
#include "memory.inc"
static struct memory fixed, work, video, command;
static int unsafe_gpu;
#ifdef LAB_AGC_V3
#include "gpu_timestamp.h"
static uint64_t seed_gpu_ticks;
static int seeded_timestamp;
#endif


#ifndef LAB_BATCH57
static int submit(uint64_t session,uint64_t seq,const struct ng_image *a,
                  const struct ng_image *b,const struct ng_image *out,int expected)
{
    uint32_t *words=(uint32_t *)command.ptr;
    volatile uint32_t *marker=(volatile uint32_t *)((uint8_t *)command.ptr+CMD_WORDS*4);
    uint32_t *graph_words=words;
    size_t capacity=CMD_WORDS-NG_DONE_WORDS;
#ifdef LAB_AGC_V3
    /* Two aligned counters share the completion marker's cache line.
     * The caller already reserves 64 bytes after the command span. */
    volatile uint64_t *stamps=(volatile uint64_t *)(words+CMD_WORDS+2);
    graph_words+=AGC_STAMP_WORDS;
    capacity-=2*AGC_STAMP_WORDS;
    stamps[0]=stamps[1]=0;
    struct ng_words beginning={words,graph_words,0};
    agc_emit_timestamp(&beginning,(uintptr_t)stamps);
    if (beginning.overflow) return 0;
#endif
    size_t count=0; int generated=0;
    if (!native_record(&recorder,session,seq,a,b,out,out,graph_words,capacity,&count,&generated) ||
        generated!=expected) return 0;
    *marker=0;
    struct ng_words ending={graph_words+count,words+CMD_WORDS,0};
#ifdef LAB_AGC_V3
    agc_emit_timestamp(&ending,(uintptr_t)(stamps+1));
#endif
    ng_emit_done(&ending,(uint64_t)(uintptr_t)marker,MARKER);
    if (ending.overflow) return 0;
#ifdef LAB_AGC_V2
    agc_mark(AGC_RECORD);
    /* Placement writes the whole graph. Later frames only patch their
     * ring slot. The completion marker lives outside the command span. */
    const struct ng_graph *graph=&recorder.graph;
    size_t offset=(size_t)graph->ring_at+(size_t)graph->place*graph->ring_step;
    if (graph->fixed_bytes>fixed.bytes || offset>graph->fixed_bytes ||
        graph->ring_step>graph->fixed_bytes-offset) return 0;
    if (!expected) flush(fixed.ptr,graph->fixed_bytes);
    else flush((char *)fixed.ptr+offset,graph->ring_step);
    flush(words,(size_t)(ending.at-words)*sizeof *words);
    flush((const void *)marker,sizeof *marker);
    agc_mark(AGC_CACHE);
#else
    flush(fixed.ptr,fixed.bytes); flush(command.ptr,command.bytes);
#endif
    struct ps5_agc_submit_description d={.words=words,.word_count=(uint32_t)(ending.at-words)};
    unsafe_gpu=1;
    if (sceAgcDriverSubmitDcb(&d) || sceAgcSuspendPoint()) return 0;
#ifdef LAB_AGC_V2
    agc_mark(AGC_SEND);
    while (sceKernelGetProcessTime()-agc_time.start<5000000) {
#else
    for (unsigned n=0;n<10000;n++) {
#endif
        flush((const void *)marker,sizeof *marker);
        if (*marker==MARKER) {
            unsafe_gpu=0;
#ifdef LAB_AGC_V2
            agc_mark(AGC_WAIT);
#endif
#ifdef LAB_AGC_V3
            uint64_t span=agc_timestamp_delta(stamps[0],stamps[1]);
            if (!expected) {
                seed_gpu_ticks=span;
                seeded_timestamp=1;
            } else {
                agc_time.gpu_ticks=seeded_timestamp ?
                    (seed_gpu_ticks && span ? seed_gpu_ticks+span : 0) : span;
                seeded_timestamp=0;
            }
#endif
            return native_complete(&recorder);
        }
#ifdef LAB_AGC_V2
        sceKernelUsleep(50);
#else
        sceKernelUsleep(500);
#endif
    }
    return 0;
}
#endif
