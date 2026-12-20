#include "local.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    const void *data;
    size_t bytes;
} Range;

static bool valid_layout(Layout layout)
{
    size_t row = WIDTH * CHANNELS;
    return layout.width == WIDTH && layout.height == HEIGHT && layout.format == RGB8 &&
           layout.stride >= row && layout.bytes >= row &&
           layout.stride <= (layout.bytes - row) / (HEIGHT - 1);
}

/* Check the declared byte ranges before accessing even the first row.
 * Only the two read-only views may share storage. */
static bool valid_storage(LocalInput a, LocalInput b, LocalOutput *out,
                          Workspace *work, size_t work_bytes)
{
    if (!out || !valid_layout(a.layout) || !valid_layout(b.layout) ||
        !valid_layout(out->layout) || work_bytes < sizeof(*work) ||
        out->decision_bytes < WIDTH * HEIGHT)
        return false;

    const Range ranges[] = {
        { a.data, a.layout.bytes }, { b.data, b.layout.bytes },
        { out->data, out->layout.bytes }, { out->decisions, out->decision_bytes },
        { work, work_bytes }, { out, sizeof(*out) }
    };
    for (size_t i = 0; i < sizeof(ranges) / sizeof(ranges[0]); ++i) {
        uintptr_t start = (uintptr_t)ranges[i].data;
        if (!ranges[i].data || ranges[i].bytes > UINTPTR_MAX - start)
            return false;
        if (i < 2)
            continue;
        for (size_t j = 0; j < i; ++j) {
            uintptr_t other = (uintptr_t)ranges[j].data;
            if (start < other + ranges[j].bytes && other < start + ranges[i].bytes)
                return false;
        }
    }
    return true;
}

static const uint8_t *pixel(const LocalInput *in, int x, int y)
{
    return in->data + (size_t)y * in->layout.stride + x * CHANNELS;
}

static BlockMotion estimate(const LocalInput *a, const LocalInput *b, int bx, int by)
{
    /* Use the same interior pixels for all candidates, even at corners. */
    int x0 = bx == 0 ? MARGIN : bx * BLOCK;
    int y0 = by == 0 ? MARGIN : by * BLOCK;
    int x1 = bx == BLOCKS_X - 1 ? WIDTH - MARGIN : (bx + 1) * BLOCK;
    int y1 = by == BLOCKS_Y - 1 ? HEIGHT - MARGIN : (by + 1) * BLOCK;
    int best_matches = -1, best_error = 0, best_length = 0;
    BlockMotion best = { { 0, 0 }, false };
    for (int dy = -MARGIN; dy <= MARGIN; ++dy) {
        for (int dx = -MARGIN; dx <= MARGIN; ++dx) {
            int matches = 0, error = 0;
            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    const uint8_t *p = pixel(a, x - dx, y - dy);
                    const uint8_t *q = pixel(b, x + dx, y + dy);
                    int difference = 0;
                    for (int c = 0; c < CHANNELS; ++c)
                        difference += abs(p[c] - q[c]);
                    matches += difference == 0;
                    error += difference;
                }
            }
            /* Iteration order breaks any remaining ties by dy, then dx. */
            int length = dx * dx + dy * dy;
            if (matches > best_matches ||
                (matches == best_matches && (error < best_error ||
                 (error == best_error && length < best_length)))) {
                best_matches = matches;
                best_error = error;
                best_length = length;
                best.d.x = dx;
                best.d.y = dy;
            }
        }
    }
    best.supported = 2 * best_matches >= (x1 - x0) * (y1 - y0);
    return best;
}

/* A stationary screen pixel cannot supply a moving background sample. */
static const uint8_t *moving_sample(const LocalInput *source, const LocalInput *other,
                                    int x, int y)
{
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT)
        return NULL;
    const uint8_t *p = pixel(source, x, y);
    return memcmp(p, pixel(other, x, y), CHANNELS) == 0 ? NULL : p;
}

enum { CLAIM_A = 1, CLAIM_B = 2 };

static Decision reconstruct(const LocalInput *a, const LocalInput *b, const Workspace *work,
                            int x, int y, uint8_t *out, uint8_t *claims)
{
    const uint8_t *chosen = pixel(a, x, y);
    if (memcmp(chosen, pixel(b, x, y), CHANNELS) == 0) {
        memcpy(out, chosen, CHANNELS);
        return STATIONARY;
    }

    /* Keep the first one-sided candidate, but favor any two-sided match. */
    static const Shift order[] = {
        { 0, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 },
        { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 }
    };
    Decision decision = FALLBACK;
    for (size_t i = 0; i < sizeof(order) / sizeof(order[0]); ++i) {
        int bx = x / BLOCK + order[i].x, by = y / BLOCK + order[i].y;
        if (bx < 0 || bx >= BLOCKS_X || by < 0 || by >= BLOCKS_Y)
            continue;
        BlockMotion block = work->blocks[by][bx];
        Shift d = block.d;
        if (!block.supported || (d.x == 0 && d.y == 0))
            continue;
        const uint8_t *p = moving_sample(a, b, x - d.x, y - d.y);
        const uint8_t *q = moving_sample(b, a, x + d.x, y + d.y);
        if (p && q) {
            if (memcmp(p, q, CHANNELS) == 0) {
                if (claims) {
                    claims[(y - d.y) * WIDTH + x - d.x] |= CLAIM_A;
                    claims[(y + d.y) * WIDTH + x + d.x] |= CLAIM_B;
                }
                memcpy(out, p, CHANNELS);
                return MATCHED;
            }
        } else if ((p || q) && decision == FALLBACK) {
            chosen = p ? p : q;
            decision = p ? A_ONLY : B_ONLY;
        }
    }
    memcpy(out, chosen, CHANNELS);
    return decision;
}

/* A strict majority avoids selecting a layer by scan order at a tie. */
static bool majority_shift(const Workspace *work, int bx, int by, Shift *winner)
{
    int votes[2 * MARGIN + 1][2 * MARGIN + 1] = { { 0 } };
    int total = 0, best = 0;
    for (int y = by - 2; y <= by + 2; ++y) {
        for (int x = bx - 2; x <= bx + 2; ++x) {
            if (y < 0 || y >= BLOCKS_Y || x < 0 || x >= BLOCKS_X)
                continue;
            BlockMotion block = work->blocks[y][x];
            if (!block.supported)
                continue;
            ++total;
            Shift d = block.d;
            int count = ++votes[d.y + MARGIN][d.x + MARGIN];
            if (count > best) {
                *winner = d;
                best = count;
            }
        }
    }
    return best >= 2 && best * 2 > total;
}

/* Resolve only holes. Neither a fallback nor a one-sided choice can
 * claim a sample and change a later decision. */
static void resolve_visibility(const LocalInput *a, const LocalInput *b,
                               LocalOutput *out, const Workspace *work,
                               const uint8_t *claims)
{
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            uint8_t *decision = &out->decisions[y * WIDTH + x];
            Shift d;
            if (*decision != FALLBACK || !majority_shift(work, x / BLOCK, y / BLOCK, &d))
                continue;
            int ax = x - d.x, ay = y - d.y, bx = x + d.x, by = y + d.y;
            if (ax < 0 || ax >= WIDTH || ay < 0 || ay >= HEIGHT ||
                bx < 0 || bx >= WIDTH || by < 0 || by >= HEIGHT)
                continue;
            bool used_a = (claims[ay * WIDTH + ax] & CLAIM_A) != 0;
            bool used_b = (claims[by * WIDTH + bx] & CLAIM_B) != 0;
            if (used_a == used_b)
                continue;
            const uint8_t *source = used_a ? pixel(b, bx, by) : pixel(a, ax, ay);
            memcpy(out->data + (size_t)y * out->layout.stride + x * CHANNELS, source, CHANNELS);
            *decision = used_a ? B_ONLY : A_ONLY;
        }
    }
}

static bool midpoint(LocalInput a, LocalInput b, LocalOutput *out,
                     Workspace *work, size_t work_bytes, uint8_t *claims)
{
    if (b.time_us <= a.time_us || b.time_us - a.time_us < 2 ||
        !valid_storage(a, b, out, work, work_bytes))
        return false;

    for (int by = 0; by < BLOCKS_Y; ++by)
        for (int bx = 0; bx < BLOCKS_X; ++bx)
            work->blocks[by][bx] = estimate(&a, &b, bx, by);

    for (int y = 0; y < HEIGHT; ++y) {
        uint8_t *row = out->data + (size_t)y * out->layout.stride;
        for (int x = 0; x < WIDTH; ++x)
            out->decisions[y * WIDTH + x] = (uint8_t)reconstruct(&a, &b, work, x, y,
                                                               row + x * CHANNELS, claims);
    }
    if (claims)
        resolve_visibility(&a, &b, out, work, claims);
    out->time_us = a.time_us + (b.time_us - a.time_us) / 2;
    return true;
}

bool local_midpoint(LocalInput a, LocalInput b, LocalOutput *out,
                    Workspace *work, size_t work_bytes)
{
    return midpoint(a, b, out, work, work_bytes, NULL);
}

static bool predict_images(const Image *a, const Image *b, Image *out,
                           uint8_t *decisions, Workspace *work, uint8_t *claims)
{
    if (!a || !b || !out)
        return false;
    Layout layout = { WIDTH, HEIGHT, RGB8, sizeof(out->rgb[0]), sizeof(out->rgb) };
    LocalInput first = { (const uint8_t *)&a->rgb, layout, a->time_us };
    LocalInput last = { (const uint8_t *)&b->rgb, layout, b->time_us };
    LocalOutput result = { (uint8_t *)&out->rgb, layout, 0, decisions, WIDTH * HEIGHT };
    if (a->width != WIDTH || a->height != HEIGHT ||
        b->width != WIDTH || b->height != HEIGHT ||
        !midpoint(first, last, &result, work, sizeof(*work), claims))
        return false;
    out->width = WIDTH;
    out->height = HEIGHT;
    out->time_us = result.time_us;
    return true;
}

bool predict_local(const Image *a, const Image *b, Image *out,
                   uint8_t decisions[WIDTH * HEIGHT], Workspace *work)
{
    return predict_images(a, b, out, decisions, work, NULL);
}

bool predict_adaptive(const Image *a, const Image *b, Image *out,
                      uint8_t decisions[WIDTH * HEIGHT], Workspace *work)
{
    uint8_t claims[WIDTH * HEIGHT] = { 0 };
    return predict_images(a, b, out, decisions, work, claims);
}
