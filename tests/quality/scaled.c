#include "scaled.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

void scratch_free(Scratch *s)
{
    free((void *)s->half[0].data);
    free((void *)s->half[1].data);
    free(s->blocks);
    *s = (Scratch){0};
}

bool scratch_init(Scratch *s, int w, int h)
{
    /* Bound all allocations, doubled coordinates and worst-case global
     * histogram cost (510 per channel) before doing any products. */
    if (w <= 2 * MARGIN || h <= 2 * MARGIN || w > 1280 || h > 720 ||
        w > INT_MAX / 510 / CHANNELS / h)
        return false;
    int cw = (w + 1) / 2, ch = (h + 1) / 2;
    *s = (Scratch){.width = w, .height = h,
                   .cols = (w + BLOCK - 1) / BLOCK, .rows = (h + BLOCK - 1) / BLOCK};
    size_t stride = cw * CHANNELS;
    for (int i = 0; i < 2; ++i)
        s->half[i] = (LocalInput){malloc(stride * ch), {cw, ch, RGB8, stride, stride * ch}, 0};
    s->blocks = calloc(s->cols * s->rows, sizeof *s->blocks);
    if (s->blocks && s->half[0].data && s->half[1].data)
        return true;
    scratch_free(s);
    return false;
}

static bool valid(const Scratch *s, Layout l, const uint8_t *data)
{
    size_t row = s->width * CHANNELS;
    return data && l.width == s->width && l.height == s->height && l.format == RGB8 &&
           l.stride >= row && l.bytes >= row &&
           l.stride <= (l.bytes - row) / (s->height - 1) &&
           l.bytes <= UINTPTR_MAX - (uintptr_t)data;
}

void scaled_reduce(LocalInput src, LocalInput dst)
{
    uint8_t *p = (uint8_t *)dst.data;
    for (int y = 0; y < src.layout.height; y += 2)
        for (int x = 0; x < src.layout.width; x += 2)
            for (int c = 0; c < CHANNELS; ++c) {
                int sum = 0, n = 0;
                for (int j = y; j < y+2 && j < src.layout.height; ++j)
                    for (int i = x; i < x+2 && i < src.layout.width; ++i) {
                        sum += texel(src, i, j)[c];
                        ++n;
                    }
                *p++ = (sum + n/2) / n;
            }
}

void render_block(LocalInput a, LocalInput b, int x, int y, GlobalEstimate global,
                  ScaledBlock *k, int m, LocalOutput out, unsigned *counts,
                  unsigned *rescues)
{
    BlockEstimate block = m == HALF_SEARCH ? k->coarse : k->refined;
    k->action[m] = m < CORRECTED ? MQ_UNCHANGED :
        confidence_action(k->coarse, k->refined, k->support,
                          (ConfidencePolicy){16, true, m == CORRECTED});
    if (k->action[m] == MQ_INHERITED)
        block.confidence = STRONG;
    if (k->action[m] == MQ_REJECTED)
        block.confidence = AMBIGUOUS;
    for (int j = y; j < y+BLOCK && j < a.layout.height; ++j)
        for (int i = x; i < x+BLOCK && i < a.layout.width; ++i) {
            uint8_t *p = out.data + j*out.layout.stride + i*CHANNELS;
            Decision d = reconstruct_view(a, b, i, j, global, block, p, rescues);
            out.decisions[j*a.layout.width+i] = d;
            ++counts[d];
        }
}

const char *scaled_prepare(Scratch *s, LocalInput a, LocalInput b, LocalOutput *out, int count)
{
    if (!s || !s->blocks || !out || !valid(s, a.layout, a.data) || !valid(s, b.layout, b.data))
        return "invalid input extent, stride or range";
    if (b.time_us <= a.time_us || b.time_us - a.time_us < 2)
        return "no interior timestamp";
    for (int m = 0; m < count; ++m)
        if (!valid(s, out[m].layout, out[m].data) || !out[m].decisions ||
            out[m].decision_bytes < (size_t)s->width * s->height ||
            out[m].decision_bytes > UINTPTR_MAX - (uintptr_t)out[m].decisions)
            return "invalid output storage";
    scaled_reduce(a, s->half[0]);
    scaled_reduce(b, s->half[1]);
    memset(s->counts, 0, sizeof s->counts);
    memset(s->rescues, 0, sizeof s->rescues);
    for (int m = 0; m < count; ++m)
        out[m].time_us = a.time_us + (b.time_us - a.time_us)/2;

    for (int y = 0; y < s->height; y += BLOCK)
        for (int x = 0; x < s->width; x += BLOCK) {
            /* Four output blocks share the top-left block's coarse estimate. */
            int row = y / BLOCK, col = x / BLOCK;
            ScaledBlock *k = s->blocks + row * s->cols + col;
            if (!(col % 2) && !(row % 2)) {
                unsigned support;
                k->coarse = search_view(s->half[0], s->half[1], x/2, y/2,
                                        (Shift){0, 0}, MOTION_RADIUS, &support);
                k->coarse.d.x *= 2;
                k->coarse.d.y *= 2;
            } else {
                k->coarse = s->blocks[(row - row % 2) * s->cols + col - col % 2].coarse;
            }
        }
    return NULL;
}

const char *scaled_compare(Scratch *s, LocalInput a, LocalInput b, LocalOutput out[METHODS])
{
    const char *error = scaled_prepare(s,a,b,out,METHODS);
    if (error) return error;
    s->global = global_view(a,b,true,NULL);
    for (int y = 0; y < s->height; y += BLOCK)
        for (int x = 0; x < s->width; x += BLOCK) {
            ScaledBlock *k = s->blocks + (y/BLOCK)*s->cols + x/BLOCK;
            k->refined = search_view(a, b, x, y, k->coarse.d, 1, &k->support);
            for (int m = 0; m < METHODS; ++m) {
                render_block(a, b, x, y, s->global, k, m, out[m], s->counts[m], &s->rescues[m]);
            }
        }
    return NULL;
}
