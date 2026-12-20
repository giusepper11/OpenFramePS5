#include "shared.h"
#include <limits.h>
#include <stdlib.h>

static Shift candidate(int i)
{
    return (Shift){i%MOTION_DIAMETER-MOTION_RADIUS, i/MOTION_DIAMETER-MOTION_RADIUS};
}

static void rank(Evidence *e)
{
    BlockEstimate best = {.costs = {INT_MAX, INT_MAX, 0}, .confidence = AMBIGUOUS};
    e->winner = e->runner = -1;
    if (e->support) {
        for (int i = 0; i < MOTION_CANDIDATES; ++i) {
            if (rank_motion_cost(&best.costs, e->cost[i])) {
                e->runner = e->winner;
                e->winner = i;
            } else if (e->runner < 0 || e->cost[i] < e->cost[e->runner])
                e->runner = i;
        }
        best.d = candidate(e->winner);
        best.confidence = block_confidence(best.costs, CHANNELS*e->support);
    }
    e->estimate = best;
}

void rank_group(Group *g)
{
    g->shared = (Evidence){0};
    for (int q = 0; q < 4; ++q) {
        Evidence *e = &g->part[q];
        rank(e);
        g->shared.support += e->support;
        for (int i = 0; i < MOTION_CANDIDATES; ++i)
            g->shared.cost[i] += e->cost[i];
    }
    rank(&g->shared);
}

enum EvidenceKind evidence_kind(const Group *g, int q)
{
    const Evidence *e = &g->part[q];
    if (!e->support) return EMPTY;
    if (e->estimate.costs.ties > 1) return TIED;
    return e->winner == g->shared.winner ? AGREES : DIFFERS;
}

bool contributions(const Group *g, int alternative, int delta[4])
{
    if (!g->shared.support) return false;
    for (int q = 0; q < 4; ++q)
        delta[q] = g->part[q].cost[alternative]-g->part[q].cost[g->shared.winner];
    return true;
}

/* Scoring only. x,y denote the full-size output block. */
Coverage footprints(Geometry s, int x, int y, Shift d, int endpoint)
{
    Coverage counts = {0};
    int offset = endpoint ? 3 : -3;
    for (int j = y/2; j < y/2+BLOCK/2 && j < (s.height+1)/2-MARGIN; ++j)
        for (int i = x/2; i < x/2+BLOCK/2 && i < (s.width+1)/2-MARGIN; ++i) {
            if (i < MARGIN || j < MARGIN) continue;
            int u = 2*(i-floor_half(d.x)+endpoint*d.x);
            int v = 2*(j-floor_half(d.y)+endpoint*d.y);
            int fg = 0, n = 0;
            for (int b = v; b < v+2 && b < s.height; ++b)
                for (int a = u; a < u+2 && a < s.width; ++a) {
                    int col = (s.flip ? s.width-1-a : a)-offset;
                    fg += col >= s.left && col < s.right && b >= s.top && b < s.bottom;
                    ++n;
                }
            if (!fg) ++counts.bg;
            else if (fg == n) ++counts.fg;
            else ++counts.mixed;
        }
    return counts;
}

enum Change seed_change(BlockEstimate shared, BlockEstimate replay)
{
    if (shared.d.x != replay.d.x || shared.d.y != replay.d.y) return SEED;
    return shared.confidence != replay.confidence ? CONFIDENCE_ONLY : SAME;
}

ScaledBlock replay_block(LocalInput a, LocalInput b, int x, int y, GlobalEstimate global,
                         BlockEstimate own, LocalOutput out, unsigned *counts, unsigned *rescues)
{
    ScaledBlock k = {.coarse = own};
    k.coarse.d.x *= 2;
    k.coarse.d.y *= 2;
    k.refined = search_view(a, b, x, y, k.coarse.d, 1, &k.support);
    render_block(a, b, x, y, global, &k, CORRECTED, out, counts, rescues);
    return k;
}

BlockEstimate policy_motion(const ScaledBlock *k, const Group *g, int q, int method,
                            ConfidenceAction *action)
{
    BlockEstimate block = method == HALF_SEARCH ? k->coarse : k->refined;
    *action = k->action[method < METHODS ? method : CORRECTED];
    if (*action == MQ_INHERITED && method >= METHODS) {
        enum EvidenceKind kind = evidence_kind(g, q);
        bool conflict = kind == DIFFERS && g->part[q].estimate.confidence == STRONG;
        if ((method != POLICY_B && kind == EMPTY) || (method != POLICY_A && conflict))
            *action = MQ_UNCHANGED;
    }
    if (*action == MQ_INHERITED) block.confidence = STRONG;
    if (*action == MQ_REJECTED) block.confidence = AMBIGUOUS;
    return block;
}

GlobalEstimate reduced_global(LocalInput a, LocalInput b, unsigned *positions)
{
    int w = a.layout.width-2*MARGIN, h = a.layout.height-2*MARGIN;
    *positions = w > 0 && h > 0 ? (unsigned)(w*h) : 0;
    if (!*positions) return (GlobalEstimate){0};
    GlobalEstimate result = global_view(a,b,true,NULL);
    result.d.x *= 2;
    result.d.y *= 2;
    return result;
}

/* Origins are in half-resolution coordinates. Clip before warping. */
void partition(Group *g, LocalInput a, LocalInput b, int left, int top)
{
    *g = (Group){0};
    for (int y = top; y < top+BLOCK && y < a.layout.height-MARGIN; ++y)
        for (int x = left; x < left+BLOCK && x < a.layout.width-MARGIN; ++x) {
            if (x < MARGIN || y < MARGIN)
                continue;
            Evidence *e = &g->part[2*((y-top)/(BLOCK/2))+(x-left)/(BLOCK/2)];
            ++e->support;
            for (int i = 0; i < MOTION_CANDIDATES; ++i) {
                Shift d = candidate(i);
                int ax = x-floor_half(d.x), ay = y-floor_half(d.y);
                const uint8_t *p = texel(a, ax, ay), *r = texel(b, ax+d.x, ay+d.y);
                for (int c = 0; c < CHANNELS; ++c)
                    e->cost[i] += abs(p[c]-r[c]);
            }
        }
    rank_group(g);
}
