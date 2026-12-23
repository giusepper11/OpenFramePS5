/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "recorder.h"
#ifdef LAB_SDK72
#include "gpu_timestamp.h"
#endif

#if defined(LAB_AGC_BARRIERS) && !defined(LAB_AGC_V3)
#error Dependency scheduling requires LAB_AGC_V3
#endif
#if defined(LAB_AGC_V2) || defined(LAB_AGC_V3)
enum { FLUSH_EACH_DISPATCH = 0 };
#else
enum { FLUSH_EACH_DISPATCH = 1 };
#endif

int native_open(struct native_recorder *r, const void *pack, uint64_t bytes,
                uint32_t width, uint32_t height, uint32_t align)
{
    if (!r || !pack) return 0;
    memset(r, 0, sizeof *r);
    if (ng_graph_open(&r->graph, pack, bytes, width, height, 1, 2, align)) return 0;
#ifdef LAB_AGC_BARRIERS
    native_plan_barriers(&r->graph, &r->barriers);
#endif
    r->ready = 1;
    return 1;
}

#ifdef LAB_AGC_BARRIERS
/* GFX10 compute dependency within one submission. The preceding layer
 * ends with CS_PARTIAL_FLUSH. Invalidate GLV and GL1 before the next
 * layer, as in Mesa 1ba9874f, gfx10_cs_emit_cache_flush and
 * ac_emit_cp_acquire_mem. Keep the encoder's fence at each list entry. */
static int acquire_layer(struct ng_words *out)
{
    static const uint32_t packet[] = {
        0xc0065800u, 0, 0xffffffffu, 0xff, 0, 0, 10, (1u << 8) | (1u << 9)
    };
    if (out->overflow || out->end - out->at < 8) {
        out->overflow = 1;
        return 0;
    }
    memcpy(out->at, packet, sizeof packet);
    out->at += 8;
    return 1;
}

static int emit_scheduled(struct native_recorder *r, uint32_t i, struct ng_words *out, unsigned *flushes)
{
    struct ng_graph *graph = &r->graph;
    int added = i >= graph->frame_real;
    unsigned start = added ? graph->frame_real : 0;
    unsigned kind = added ? NGP_ADDED_LIST : NGP_REAL;
    const struct ngp_list *list = graph->lists + graph->list_of[kind][graph->state];
    unsigned end = list->first_pass + list->pass_count;
    unsigned slot = list->first_pass + i - start;
    unsigned pass = r->barriers.pass[slot];
    int end_layer = slot + 1 == end || r->barriers.first[slot + 1];

    /* The pinned encoder gets its barrier and automatic flush flags from
     * the original pass and its original successor. The successor is
     * restored before the next emission. Keep the encoder's binding offsets
     * and final flush if this pass was last in the original list. */
    int fence = r->barriers.first[slot];
    if (fence && r->local_acquire && !added && i) {
        if (!acquire_layer(out)) return -1;
        fence = 0;
    }
    uint8_t original = graph->pass_flags[pass];
    graph->pass_flags[pass] = (uint8_t)((original & ~NG_GRAPH_BARRIER) |
        (fence ? NG_GRAPH_BARRIER : 0));
    int original_last = pass + 1 == end;
    uint8_t next = original_last ? 0 : graph->pass_flags[pass + 1];
    if (!original_last) graph->pass_flags[pass + 1] &= (uint8_t)~NG_GRAPH_BARRIER;
    int rc = ng_graph_emit(graph, r->fixed_gpu, start + pass - list->first_pass, out, end_layer);
    graph->pass_flags[pass] = original;
    if (!original_last) graph->pass_flags[pass + 1] = next;
    *flushes += end_layer || original_last;
    return rc;
}
#endif

int native_place(struct native_recorder *r, uint8_t *cpu, uint64_t gpu, uint64_t images_gpu)
{
    if (!r || !r->ready || r->pending || !cpu || r->valid) return 0;
    if (ng_graph_place(&r->graph, cpu, gpu, images_gpu)) return 0;
    r->fixed_cpu = cpu;
    r->fixed_gpu = gpu;
    return 1;
}

int native_record(struct native_recorder *r, uint64_t session, uint64_t sequence,
                  const struct ng_image *older, const struct ng_image *newer,
                  const struct ng_image *scratch, const struct ng_image *added,
                  uint32_t *commands, size_t capacity, size_t *words, int *generated)
{
    if (!r || !r->ready || !r->fixed_cpu || r->pending || !session || !commands ||
        !words || !generated || capacity > SIZE_MAX / sizeof *commands) return 0;
    *words = 0;
    *generated = 0;
    if (r->valid && (session != r->session || r->sequence == UINT64_MAX ||
                     sequence != r->sequence + 1)) return 0;
#ifdef LAB_AGC_V3
    r->stats = (struct native_barrier_stats){0};
    const uint32_t first_barrier = r->graph.barrier_no;
#endif
    const float phase = 0.5f;
    struct ng_graph_io io = { newer, older, scratch, added, &phase, 1 };
    uint32_t count = ng_graph_frame(&r->graph, r->fixed_cpu, r->fixed_gpu, &io);
    if (!count) return 0;
    struct ng_words out = { commands, commands + capacity, 0 };
#ifdef LAB_AGC_BARRIERS
    unsigned flushes = 0;
#endif
    for (uint32_t i = 0; i < count; ++i) {
#ifdef LAB_SDK72
        if (r->split_stamp && i==r->graph.frame_real)
            agc_emit_timestamp(&out,r->split_stamp);
#endif
#ifdef LAB_AGC_BARRIERS
        if (emit_scheduled(r, i, &out, &flushes)) {
#else
        if (ng_graph_emit(&r->graph, r->fixed_gpu, i, &out, FLUSH_EACH_DISPATCH)) {
#endif
            /* Graph state has advanced. It must be placed again after a clear. */
            r->fixed_cpu = NULL;
            r->valid = 0;
            return 0;
        }
    }
    *words = (size_t)(out.at - commands);
#ifdef LAB_AGC_V3
    const unsigned barriers = r->graph.barrier_no - first_barrier;
#ifndef LAB_AGC_BARRIERS
    /* In the scheduled mode each barrier starts a group, including the
     * first group of each list. Each group ends with one partial flush. */
    const unsigned flushes = FLUSH_EACH_DISPATCH ? count : barriers;
#endif
    r->stats = (struct native_barrier_stats){
        .dispatches = count, .barriers = barriers,
        .flushes = flushes, .words = (unsigned)*words
    };
#endif
    *generated = ng_graph_adds(&r->graph) == 1;
    r->pending_session = session;
    r->pending_sequence = sequence;
    r->pending = 1;
    return 1;
}

int native_complete(struct native_recorder *r)
{
    if (!r || !r->pending) return 0;
    r->session = r->pending_session;
    r->sequence = r->pending_sequence;
    r->pending = 0;
    r->valid = 1;
    return 1;
}

int native_reset(struct native_recorder *r)
{
    if (!r || !r->ready || r->pending) return 0;
    r->fixed_cpu = NULL;
    r->valid = 0;
    r->session = r->sequence = 0;
#ifdef LAB_AGC_V3
    r->stats = (struct native_barrier_stats){0};
#endif
    return 1;
}

int native_abandon(struct native_recorder *r)
{
    if (!r || !r->ready || !r->pending) return 0;
    r->pending = 0;
    return native_reset(r);
}
