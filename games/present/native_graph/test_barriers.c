/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "recorder.h"

enum { WORDS = 65536 };
static struct native_recorder recorder;
static uint32_t commands[WORDS];

static int aliases(const struct ng_graph *g, unsigned a, unsigned b)
{
    unsigned x = g->images[a].role, y = g->images[b].role;
    if (x == NGP_WORK || y == NGP_WORK) return a == b;
    if (x == NGP_SCRATCH) x = NGP_ADDED;
    if (y == NGP_SCRATCH) y = NGP_ADDED;
    return x == y;
}

static void verify_order(const struct ng_graph *g, const struct ngp_list *list)
{
    unsigned first = list->first_pass, end = first + list->pass_count;
    unsigned level[NG_GRAPH_PASSES_MAX] = {0};
    unsigned group = 0;
    assert(recorder.barriers.first[first] == 1);
    for (unsigned slot = first; slot < end; ++slot) {
        unsigned pass = recorder.barriers.pass[slot];
        assert(pass >= first && pass < end && !level[pass]);
        group += recorder.barriers.first[slot];
        level[pass] = group;
    }
    for (unsigned i = first; i < end; ++i) {
        const struct ngp_pass *p = g->passes + i;
        for (unsigned j = i + 1; j < end; ++j) {
            const struct ngp_pass *q = g->passes + j;
            for (unsigned u = 0; u < p->bind_count; ++u) {
                const struct ngp_bind *a = g->binds + p->first_bind + u;
                if (a->kind == NGP_BLOCK) continue;
                for (unsigned v = 0; v < q->bind_count; ++v) {
                    const struct ngp_bind *b = g->binds + q->first_bind + v;
                    if (b->kind != NGP_BLOCK && (a->kind == NGP_WRITE || b->kind == NGP_WRITE)
                        && aliases(g, a->image, b->image))
                        assert(level[i] < level[j]);
                }
            }
        }
    }
}

static unsigned verify_stream(struct ng_graph *g, size_t words, unsigned first_barrier)
{
    size_t offset = 0;
    unsigned original_words = 0, flushes = 0, barrier = first_barrier, dispatches = 0;
    unsigned lists = 1 + ng_graph_adds(g);
    for (unsigned i = 0; i < lists; ++i) {
        unsigned index = g->list_of[i][g->state];
        const struct ngp_list *list = g->lists + index;
        unsigned end = list->first_pass + list->pass_count;
        original_words += ng_graph_list_words(g, index, 0);
        for (unsigned slot = list->first_pass; slot < end; ++slot) {
            unsigned pass = recorder.barriers.pass[slot];
            if (recorder.local_acquire && !i && slot!=list->first_pass &&
                recorder.barriers.first[slot]) {
                const uint32_t acquire[]={0xc0065800,0,0xffffffff,255,0,0,10,0x300};
                assert(offset>=2 && commands[offset-1]==0x407 && offset+8<=words);
                assert(!memcmp(commands+offset,acquire,sizeof acquire));
                offset+=8;
            } else if (recorder.barriers.first[slot]) {
                uint32_t expected[NG_BARRIER_WORDS];
                struct ng_words out = { expected, expected + NG_BARRIER_WORDS, 0 };
                ng_emit_barrier(&out, recorder.fixed_gpu, ++barrier);
                assert(offset + NG_BARRIER_WORDS <= words);
                assert(!memcmp(commands + offset, expected, sizeof expected));
                offset += NG_BARRIER_WORDS;
            }
            /* Compare the scheduled dispatch to its original metadata and
             * table address. Force the reference encoder's flush and strip
             * its barrier, which are checked independently. */
            uint8_t flag = g->pass_flags[pass];
            g->pass_flags[pass] &= (uint8_t)~NG_GRAPH_BARRIER;
            uint32_t expected[NG_DISPATCH_MAX_WORDS];
            struct ng_words out = { expected, expected + NG_DISPATCH_MAX_WORDS, 0 };
            unsigned dispatch = i * g->frame_real + pass - list->first_pass;
            assert(!ng_graph_emit(g, recorder.fixed_gpu, dispatch, &out, 1));
            g->pass_flags[pass] = flag;
            int has_flush = pass + 1 == end || slot + 1 == end || recorder.barriers.first[slot + 1];
            size_t n = (size_t)(out.at - expected) - (has_flush ? 0 : 2);
            assert(offset + n <= words && !memcmp(commands + offset, expected, n * sizeof *expected));
            offset += n;
            flushes += has_flush;
            ++dispatches;
        }
    }
    const struct native_barrier_stats stats = recorder.stats;
    assert(offset == words && stats.words == words && original_words > words);
    assert(stats.dispatches == dispatches && stats.barriers == barrier - first_barrier && stats.flushes == flushes);
    return original_words;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    long size = ftell(file);
    assert(size > 0 && size <= 16 * 1024 * 1024 && !fseek(file, 0, SEEK_SET));
    void *pack = malloc((size_t)size);
    assert(pack && fread(pack, 1, (size_t)size, file) == (size_t)size && !fclose(file));
    unsigned width=3840,height=2160;
    if (!native_open(&recorder, pack, (uint64_t)size, width, height, 65536)) {
        width=1920; height=1080;
        assert(native_open(&recorder,pack,(uint64_t)size,width,height,4096));
        recorder.local_acquire=1;
    }
    struct ng_graph *g = &recorder.graph;
    for (unsigned i = 0; i < g->pack->list_count; ++i) verify_order(g, g->lists + i);
    uint8_t *fixed = calloc(1, (size_t)g->fixed_bytes);
    uint64_t gpu = ((uint64_t)g->address32_hi << 32) | 0x100000u;
    assert(fixed && native_place(&recorder, fixed, gpu, 0x1000000000ull));
    struct ng_image a, b, out;
    assert(!ng_image_linear(&a, NG_FMT_RGBA8, width, height));
    a.address = 0x2000000000ull;
    b = out = a;
    b.address = 0x2100000000ull;
    out.address = 0x2200000000ull;
    for (unsigned i = 0; i <= g->pack->states; ++i) {
        size_t words;
        int generated;
        unsigned first_barrier = g->barrier_no;
        assert(native_record(&recorder, 1, i, &a, &b, &out, &out, commands, WORDS, &words, &generated));
        assert(generated == !!i);
        unsigned original_words = verify_stream(g, words, first_barrier);
        printf("state=%u generated=%d dispatches=%u barriers=%u flushes=%u words=%zu original_words=%u\n",
               g->state, generated, recorder.stats.dispatches, recorder.stats.barriers,
               recorder.stats.flushes, words, original_words);
        assert(native_complete(&recorder));
    }
    free(fixed);
    free(pack);
    return 0;
}
