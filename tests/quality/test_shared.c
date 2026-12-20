#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "shared check failed at line %d: %s\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); } } while (0)

static void compare(int w, int h, int left, int top, bool flat)
{
    uint8_t p[32*32*3], r[sizeof p];
    for (size_t i = 0; i < sizeof p; ++i) {
        p[i] = flat ? 0 : (uint8_t)(i*17+i/31);
        r[i] = flat ? 0 : (uint8_t)(i*13+i/7);
    }
    LocalInput a = {p, {w,h,RGB8,3*w,3*w*h}, 0}, b = {r,a.layout,2};
    Group g;
    partition(&g,a,b,left,top);
    unsigned support;
    BlockEstimate ref = search_view(a,b,left,top,(Shift){0,0},MOTION_RADIUS,&support);
    BlockEstimate got = g.shared.estimate;
    CHECK(g.shared.support == support && got.d.x == ref.d.x && got.d.y == ref.d.y);
    CHECK(got.confidence == ref.confidence && got.costs.ties == ref.costs.ties);
    CHECK(got.costs.best == ref.costs.best && got.costs.second == ref.costs.second);
    int index = 0;
    for (int dy = -8; dy <= 8; ++dy)
        for (int dx = -8; dx <= 8; ++dx) {
            int cost = 0;
            for (int y = top; y < top+8; ++y)
                for (int x = left; x < left+8; ++x) {
                    if (x < 4 || y < 4 || x+4 >= w || y+4 >= h) continue;
                    int u = x+4-(dx+8)/2, v = y+4-(dy+8)/2;
                    for (int c = 0; c < 3; ++c)
                        cost += abs(p[3*(v*w+u)+c]-r[3*((v+dy)*w+u+dx)+c]);
                }
            CHECK(g.shared.cost[index++] == cost);
        }
}

static void margins(void)
{
    Group g = {0};
    int d[4];
    rank_group(&g);
    CHECK(!contributions(&g,g.shared.runner,d) && evidence_kind(&g,0) == EMPTY);
    for (int q = 0; q < 2; ++q) {
        g.part[q].support = 1;
        for (int i = 0; i < MOTION_CANDIDATES; ++i)
            g.part[q].cost[i] = 50;
    }
    int *a = g.part[0].cost, *b = g.part[1].cost;
    a[0] = 0; a[1] = 7; a[2] = 3;
    b[0] = 12; b[1] = 0; b[2] = 5;
    rank_group(&g);
    CHECK(evidence_kind(&g,0) == DIFFERS && evidence_kind(&g,1) == AGREES);
    CHECK(contributions(&g,g.shared.runner,d) && d[0] == -4 && d[1] == 5);
    CHECK(contributions(&g,g.part[0].winner,d) && d[0] == -7 && d[1] == 12);
    CHECK(!d[2] && !d[3]);
    b[0] = 7;
    rank_group(&g);
    CHECK(g.shared.estimate.costs.ties == 2 && g.shared.winner == 0);
    CHECK(contributions(&g,g.shared.runner,d) && d[0]+d[1] == 0);
    a[1] = 0;
    rank_group(&g);
    CHECK(evidence_kind(&g,0) == TIED && g.part[0].winner == 0);
}

static void coverage(void)
{
    /* Midpoint columns 8..15 are all background. A covers 16..20,
     * including a partial last column. B covers 2..7 and rows 16..20. */
    Geometry s = {21,21,16,21,0,21,0};
    Shift d = {-7,7};
    Coverage a = footprints(s,8,8,d,0), b = footprints(s,8,8,d,1);
    CHECK(a.fg == 3 && a.bg == 6 && !a.mixed);
    CHECK(!b.fg && b.bg == 9 && !b.mixed);
    s.flip = 1;
    d.x = 7;
    /* A maps to native columns 18,17 | 16,15 | 14,13.
     * B maps to 4,3 | 2,1 | 0. */
    a = footprints(s,8,8,d,0);
    b = footprints(s,8,8,d,1);
    CHECK(a.fg == 6 && !a.bg && a.mixed == 3);
    CHECK(!b.fg && b.bg == 9 && !b.mixed);
    s.left = 0;
    s.right = 2;
    b = footprints(s,8,8,d,1);
    CHECK(b.fg == 3 && b.bg == 6 && !b.mixed);
}

static void replay(void)
{
    uint8_t p[16*16*3] = {0}, r[sizeof p], data[METHODS+1][sizeof p], map[METHODS+1][256];
    memset(r,100,sizeof r);
    LocalInput a = {p,{16,16,RGB8,48,sizeof p},0}, b = {r,a.layout,2};
    LocalOutput out[METHODS+1];
    for (int m = 0; m <= METHODS; ++m)
        out[m] = (LocalOutput){data[m],a.layout,1,map[m],256};
    Scratch s;
    CHECK(scratch_init(&s,16,16) && !scaled_compare(&s,a,b,out));
    uint8_t saved[METHODS][sizeof p], decisions[METHODS][256];
    memcpy(saved,data,sizeof saved);
    memcpy(decisions,map,sizeof decisions);
    Group g = {0};
    rank_group(&g);
    unsigned counts[DECISION_COUNT] = {0}, rescues = 0;
    GlobalEstimate global = {.reliable = true};
    ScaledBlock k = replay_block(a,b,0,0,global,g.part[0].estimate,out[METHODS],counts,&rescues);
    CHECK(!k.coarse.d.x && !k.coarse.d.y && k.coarse.confidence == AMBIGUOUS);
    CHECK(rescues == 64 && counts[MATCHED] == 64 && data[METHODS][0] == 50);
    g.part[0].support = 1;
    rank_group(&g);
    global.reliable = false;
    ScaledBlock tied = replay_block(a,b,0,0,global,g.part[0].estimate,out[METHODS],counts,&rescues);
    CHECK(tied.coarse.costs.ties == MOTION_CANDIDATES && tied.coarse.d.x == -16);
    CHECK(seed_change(k.coarse,tied.coarse) == SEED && counts[FALLBACK] == 64);
    for (int y = 0; y < 8; ++y) CHECK(!memcmp(data[METHODS]+48*y,p+48*y,24));
    BlockEstimate strong = {.confidence = STRONG};
    ScaledBlock same = replay_block(a,b,0,0,global,strong,out[METHODS],counts,&rescues);
    CHECK(seed_change(k.coarse,same.coarse) == CONFIDENCE_ONLY);
    CHECK(seed_change(k.refined,same.refined) == SAME);
    CHECK(!memcmp(saved,data,sizeof saved) && !memcmp(decisions,map,sizeof decisions));
    scratch_free(&s);
}

static void policies(void)
{
    Group g = {0};
    ScaledBlock k = {.coarse = {.d = {6,0}, .confidence = STRONG},
                     .refined = {.d = {6,0}, .confidence = WEAK}};
    k.action[CORRECTED] = MQ_INHERITED;
    Evidence *e = &g.part[0];
    for (int i = 0; i < 6; ++i) {
        e->support = i ? 16 : 0;
        e->winner = i == 1 ? 0 : 1;
        e->estimate.costs.ties = i == 2 ? 2 : 1;
        e->estimate.confidence = i == 3 ? WEAK : STRONG;
        if (i == 5) k.action[CORRECTED] = MQ_REJECTED;
        for (int m = POLICY_A; m <= POLICY_C; ++m) {
            ConfidenceAction action;
            BlockEstimate r = policy_motion(&k,&g,0,m,&action);
            bool stop = (i == 0 && m != POLICY_B) || (i == 4 && m != POLICY_A);
            CHECK(action == (i == 5 ? MQ_REJECTED : stop ? MQ_UNCHANGED : MQ_INHERITED));
            CHECK(r.confidence == (i == 5 ? AMBIGUOUS : stop ? WEAK : STRONG));
            CHECK(r.d.x == 6 && !r.d.y && k.coarse.d.x == 6 && k.refined.confidence == WEAK);
        }
    }
}

static void global_scales(void)
{
    uint8_t p[21*17*3], r[sizeof p], rgb[3];
    LocalInput a = {p,{21,17,RGB8,63,sizeof p},0}, b = {r,a.layout,2};
    unsigned support, rescues = 0;
    for (int d = -3; d <= 3; ++d) {
        for (int y = 0; y < 17; ++y)
            for (int x = 0; x < 21; ++x)
                for (int c = 0; c < 3; ++c) {
                    int i = (y*21+x)*3+c, u = x-d;
                    p[i] = 20+(x*x+17*y*y+c*x*y)%190;
                    r[i] = 20+(u*u+17*y*y+c*u*y+1900)%190+d*4;
                }
        GlobalEstimate g = reduced_global(a,b,&support);
        CHECK(support == 13*9 && g.reliable && g.costs.best == 0 && g.costs.ties == 1);
        CHECK(g.d.x == 2*d && !g.d.y && g.exposure == 4*d);
        if (d) {
            BlockEstimate weak = {.confidence = WEAK};
            Decision z = reconstruct_view(a,b,0,0,g,weak,rgb,&rescues);
            CHECK(z == (d > 0 ? B_ONLY : A_ONLY));
            CHECK(rgb[0] == (d > 0 ? r[3*d]-2*d : p[-3*d]+2*d));
        }
    }
    CHECK(rescues == 6);
    memset(p,0,sizeof p);
    memset(r,1,sizeof r);
    GlobalEstimate g = reduced_global(a,b,&support);
    CHECK(!g.reliable && g.costs.ties == 289 && g.d.x == -16 && g.d.y == -16);
    a.layout.width = b.layout.width = 8;
    g = reduced_global(a,b,&support);
    CHECK(!support && !g.reliable && !g.costs.ties);
    CHECK(reconstruct_view(a,b,0,0,g,(BlockEstimate){.confidence=WEAK},rgb,&rescues) == FALLBACK);
    CHECK(!memcmp(rgb,p,3) && rescues == 6);
}

int main(void)
{
    global_scales();
    policies();
    replay();
    coverage();
    margins();
    compare(32,32,8,8,false);
    compare(21,19,8,8,false);
    compare(21,19,16,8,false);
    compare(32,32,0,0,true);
    compare(19,19,16,16,false);
    return 0;
}
