#include "sparse.h"
#include <limits.h>
#include <stdlib.h>

Shift sparse_shift(int index)
{
    return (Shift){index%MOTION_DIAMETER-MOTION_RADIUS,
                   index/MOTION_DIAMETER-MOTION_RADIUS};
}

Shift sparse_position(Layout l, Pattern pattern, int col, int row)
{
    int phase = 0;
    if (pattern == ROTATING_PHASE)
        phase = col%2 + 2*(row%2);
    if (pattern == HASH_PRIMARY || pattern == HASH_SECONDARY) {
        uint32_t v = col*0x9e3779b1u ^ row*0x85ebca77u;
        if (pattern == HASH_SECONDARY) v ^= 0x51ed270bu;
        v = (v ^ (v >> 16))*0x7feb352du;
        phase = (v ^ (v >> 15)) & 3;
    }
    int x = MARGIN+2*col, y = MARGIN+2*row;
    if (x+1 < l.width-MARGIN) x += phase%2;
    if (y+1 < l.height-MARGIN) y += phase/2;
    return (Shift){x,y};
}

void sparse_screen(LocalInput a, LocalInput b, Pattern pattern, Screen *screen)
{
    GlobalEstimate g = {.costs = {INT_MAX,INT_MAX,0}};
    int cols = (a.layout.width-2*MARGIN+1)/2;
    int rows = (a.layout.height-2*MARGIN+1)/2;
    int samples = cols*rows*CHANNELS;
    screen->support = cols*rows;
    for (int i = 0; i < MOTION_CANDIDATES; ++i) {
        Shift d = sparse_shift(i);
        int histogram[511] = {0};
        for (int row = 0; row < rows; ++row)
            for (int col = 0; col < cols; ++col) {
                Shift p = sparse_position(a.layout,pattern,col,row);
                int x = p.x-floor_half(d.x), y = p.y-floor_half(d.y);
                const uint8_t *u = texel(a,x,y), *v = texel(b,x+d.x,y+d.y);
                for (int c = 0; c < CHANNELS; ++c)
                    ++histogram[255+v[c]-u[c]];
            }
        GlobalCandidate t = global_histogram(histogram,true,samples);
        screen->table[i] = t;
        if (rank_motion_cost(&g.costs,t.cost)) {
            g.d = d;
            g.exposure = t.exposure;
        }
    }
    g.reliable = g.costs.best <= 9*samples &&
        (g.costs.second-g.costs.best >= 2*samples || (!g.costs.best && g.costs.second));
    screen->direct = g;
}

typedef struct { int index, cost; } Ranked;

/* Stable insertion retains the first omitted lower bound, even at the cap. */
Certificate certify(const Screen *s, unsigned positions, Trial trial, void *context)
{
    Ranked top[FINALISTS+1];
    for (int i = 0; i < MOTION_CANDIDATES; ++i) {
        Ranked item = {i,s->table[i].cost};
        int j = i <= FINALISTS ? i : FINALISTS+1;
        while (j && top[j-1].cost > item.cost) {
            if (j <= FINALISTS) top[j] = top[j-1];
            --j;
        }
        if (j <= FINALISTS) top[j] = item;
    }

    Certificate result = {.best.costs = {INT_MAX,INT_MAX,0}};
    GlobalEstimate *g = &result.best;
    int64_t samples = (int64_t)positions*CHANNELS;
    for (int k = 0; k < FINALISTS; ++k) {
        int i = top[k].index;
        GlobalCandidate t = trial(context,i);
        result.rereads += positions;
        ++result.examined;
        if (rank_motion_cost(&g->costs,t.cost)) {
            g->d = sparse_shift(i);
            g->exposure = t.exposure;
        }
        int b = g->costs.best, c = g->costs.second;
        int u = result.unseen = top[k+1].cost;
        /* Min over E of a subset sum bounds the full minimum from below.
         * Never normalize the omitted costs to full support. */
        int l = result.bound = c < u ? c : u;
        if (b <= 9*samples && (l >= b+2*samples || (b == 0 && l > 0))) {
            result.verdict = ACCEPTED;
            g->reliable = true;
        } else if (!c)
            result.verdict = AMBIGUOUS_ZERO;
        else if (b > 9*samples && u > 9*samples)
            result.verdict = TOO_COSTLY;
        else
            continue;
        break;
    }
    return result;
}

static GlobalCandidate rescore(void *context, int index)
{
    LocalInput *frame = context;
    return global_trial(frame[0],frame[1],sparse_shift(index));
}

Certificate sparse_verify(const Screen *s, LocalInput a, LocalInput b)
{
    LocalInput frame[] = {a,b};
    return certify(s,(a.layout.width-2*MARGIN)*(a.layout.height-2*MARGIN),rescore,frame);
}

const char *sparse_compare(Scratch *s, LocalInput a, LocalInput b,
                           LocalOutput out[PATHS], SparseRun *run)
{
    if (!s || !run || !s->blocks) return "missing sparse storage";
    uint64_t n = (s->width-8)*(s->height-8);
    uint64_t m = ((s->width-7)/2)*((s->height-7)/2);
    if (289*m + FINALISTS*n > 3*289*n/10) return "sparse budget exceeded";
    const char *error = scaled_prepare(s,a,b,out,PATHS);
    if (error) return error;

    *run = (SparseRun){0};
    for (int seed = 0; seed < 2; ++seed) {
        Screen screen;
        sparse_screen(a,b,seed ? HASH_SECONDARY : HASH_PRIMARY,&screen);
        run->support = screen.support;
        run->cert[seed] = sparse_verify(&screen,a,b);
        run->motion[DIRECT_0+2*seed] = screen.direct;
        run->motion[VERIFIED_0+2*seed] = run->cert[seed].best;
    }
    render_global_paths(s,a,b,out,run,PATHS);
    return NULL;
}

void render_global_paths(Scratch *s, LocalInput a, LocalInput b,
                         LocalOutput *out, SparseRun *run, int paths)
{
    /* Only the control sees an unrestricted global search. */
    run->motion[CONTROL] = global_view(a,b,true,NULL);
    for (int i = 0; i < paths; ++i) {
        unsigned counts[DECISION_COUNT] = {0};
        for (int y = 0; y < s->height; y += BLOCK)
            for (int x = 0; x < s->width; x += BLOCK) {
                ScaledBlock *k = s->blocks+(y/BLOCK)*s->cols+x/BLOCK;
                render_block(a,b,x,y,run->motion[i],k,HALF_SEARCH,out[i],counts,&run->used[i]);
            }
    }
}

/* The reference samples a translated opaque rectangle on a static field.
 * Coverage is linear in x. The background never moves. */
void sparse_fixture(LocalOutput images[3], int id)
{
    int w = images[0].layout.width, h = images[0].layout.height;
    int left = w/4*2 + id%2, top = h/4*2 + (id/2)%2;
    int size = id == PATCH_CONTROL ? 5 : 1;
    for (int t = 0; t < 3; ++t)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                uint8_t *rgb = images[t].data + y*images[t].layout.stride + 3*x;
                int u = 2*(x-left)-3*t;
                int coverage = 0;
                if (y >= top && y < top+size)
                    coverage = (u >= 0 && u < 2*size) + (u >= -1 && u < 2*size-1);
                for (int c = 0; c < 3; ++c) {
                    int bg = id == PATCH_CONTROL ? 32+(x*13+y*31+c*17+x*y)%128 : 128;
                    int value = (bg*(2-coverage)+224*coverage+1)/2;
                    if (id == PERIODIC_CONTROL)
                        value = t == 1 ? 128 : ((x+y+t/2)%2 ? 224 : 32);
                    rgb[c] = value;
                }
            }
}
