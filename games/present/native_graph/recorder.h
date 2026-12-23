/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_NATIVE_GRAPH_RECORDER_H
#define OPENFRAME_NATIVE_GRAPH_RECORDER_H

#include <stddef.h>
#include "ng_graph.h"
#ifdef LAB_AGC_BARRIERS
#include "barrier_plan.h"
#endif

#ifdef LAB_AGC_V3
/* One successful recording. Counts exclude submission framing and timestamps. */
struct native_barrier_stats {
    unsigned dispatches, barriers, flushes, words;
};
#endif

/* Experimental single-flight recorder. The embedding application owns all
 * GPU memory and must serialize access. Nothing here submits commands. The
 * caller validates surface formats, disjoint allocations, visibility and
 * lifetime, and keeps pack and both memory pieces alive until completion.
 * Open only a fresh recorder or one whose previous work has been drained. */
struct native_recorder {
    struct ng_graph graph;
    uint8_t *fixed_cpu;
    uint64_t fixed_gpu;
    uint64_t session, sequence, pending_session, pending_sequence;
    unsigned ready, pending, valid;
#ifdef LAB_SDK72
    uint64_t split_stamp;
#endif
#ifdef LAB_AGC_V3
    struct native_barrier_stats stats;
#endif
#ifdef LAB_AGC_BARRIERS
    struct native_barrier_plan barriers;
    unsigned local_acquire;
#endif
};

int native_open(struct native_recorder *r, const void *pack, uint64_t bytes,
                uint32_t width, uint32_t height, uint32_t align);
/* The caller must zero all work images before placing or resetting them. */
int native_place(struct native_recorder *r, uint8_t *cpu, uint64_t gpu, uint64_t images_gpu);
/* On success, words is the number of 32-bit command words. A seed produces
 * no added frame; the next consecutive input produces one at phase 0.5. */
int native_record(struct native_recorder *r, uint64_t session, uint64_t sequence,
                  const struct ng_image *older, const struct ng_image *newer,
                  const struct ng_image *scratch, const struct ng_image *added,
                  uint32_t *commands, size_t capacity, size_t *words, int *generated);
/* Call only after successful submission and confirmed GPU completion. */
int native_complete(struct native_recorder *r);
/* Only after outstanding GPU work is drained; requires zeroing work images
 * and calling native_place again before another recording. */
int native_reset(struct native_recorder *r);
/* After an abandoned recording or failed submission, call only after all
 * potentially submitted GPU work has been drained. Re-place after clearing. */
int native_abandon(struct native_recorder *r);
#endif
