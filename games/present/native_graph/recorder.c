/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "recorder.h"

int native_open(struct native_recorder *r, const void *pack, uint64_t bytes,
                uint32_t width, uint32_t height, uint32_t align)
{
    if (!r || !pack) return 0;
    memset(r, 0, sizeof *r);
    if (ng_graph_open(&r->graph, pack, bytes, width, height, 1, 2, align)) return 0;
    r->ready = 1;
    return 1;
}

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
    const float phase = 0.5f;
    struct ng_graph_io io = { newer, older, scratch, added, &phase, 1 };
    uint32_t count = ng_graph_frame(&r->graph, r->fixed_cpu, r->fixed_gpu, &io);
    if (!count) return 0;
    struct ng_words out = { commands, commands + capacity, 0 };
    for (uint32_t i = 0; i < count; ++i) {
        if (ng_graph_emit(&r->graph, r->fixed_gpu, i, &out, 1)) {
            /* Graph state has advanced. It must be placed again after a clear. */
            r->fixed_cpu = NULL;
            r->valid = 0;
            return 0;
        }
    }
    *words = (size_t)(out.at - commands);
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
    return 1;
}

int native_abandon(struct native_recorder *r)
{
    if (!r || !r->ready || !r->pending) return 0;
    r->pending = 0;
    return native_reset(r);
}
