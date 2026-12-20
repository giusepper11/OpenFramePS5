#include "progressive.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"progressive:%d: %s\n",__LINE__,#x); exit(1); } } while (0)

enum { W=23, H=19, STRIDE=3*W+5, N=(W-8)*(H-8) };
typedef struct {
    LocalInput a,b;
    Shift d;
    int seen[H][W], hist[511], residual[3*N], n;
} Samples;

static void sample(void *ctx, int x, int y)
{
    Samples *s = ctx;
    CHECK(x >= 4 && x < s->a.layout.width-4 && y >= 4 && y < s->a.layout.height-4);
    CHECK(!s->seen[y][x]++);
    int u = x+4-(s->d.x+8)/2, v = y+4-(s->d.y+8)/2;
    int i = u+s->d.x, j = v+s->d.y;
    CHECK(u >= 0 && v >= 0 && i >= 0 && j >= 0);
    CHECK(u < s->a.layout.width && v < s->a.layout.height);
    CHECK(i < s->a.layout.width && j < s->a.layout.height);
    for (int c = 0; c < 3; ++c) {
        int r = s->b.data[j*STRIDE+3*i+c]-s->a.data[v*STRIDE+3*u+c];
        ++s->hist[r+255];
        s->residual[s->n++] = r;
    }
}

static void coverage(void)
{
    uint8_t data[H*STRIDE] = {0};
    data[10*STRIDE+3*12] = 255;
    for (int width = 13; width <= W; width += 10) {
        LocalInput a = {data,{width,H,RGB8,STRIDE,sizeof data},1};
        Anchors keys = extrema(a);
        CHECK(keys.count == (width == W ? 6 : 0));
        if (keys.count) CHECK(keys.point[1].x == 12 && keys.point[1].y == 10);
        for (int k = 0; k < 289; ++k)
            for (int order = 0; order < 2; ++order) {
                Shift d = sparse_shift(k);
                Pilot p = pilot(a.layout,d,order ? keys : (Anchors){0});
                Samples s = {.a=a,.b=a,.d=d};
                if (order && keys.count) {
                    CHECK(p.point[0].x == 4+(d.x+8)/2);
                    CHECK(p.point[1].y == 6+(d.y+8)/2);
                } else CHECK(p.count == (width == W ? 64 : 40));
                for (int phase = -1; phase < 64; ++phase) visit_phase(&p,phase,sample,&s);
                CHECK(s.n == 3*(width-8)*(H-8));
            }
    }
}

static int ascending(const void *a, const void *b)
{
    return *(const int *)a-*(const int *)b;
}

static void prefixes(void)
{
    uint8_t a[H*STRIDE], b[H*STRIDE];
    LocalInput first = {a,{W,H,RGB8,STRIDE,sizeof a},0}, last = {b,first.layout,2};
    for (int sign = -1; sign <= 1; sign += 2) {
        for (int i = 0; i < H*STRIDE; ++i) {
            a[i] = (i*i+19*i)%256;
            int value = a[i]+sign*36;
            b[i] = value < 0 ? 0 : value > 255 ? 255 : value;
        }
        int changes = 0;
        for (int k = 0; k < 289; ++k) {
            Shift d = sparse_shift(k);
            Samples s = {.a=first,.b=last,.d=d};
            Pilot p = pilot(first.layout,d,extrema(first));
            GlobalCandidate prev = {0};
            for (int phase = -1; phase < 64; ++phase) {
                visit_phase(&p,phase,sample,&s);
                qsort(s.residual,s.n,sizeof(int),ascending);
                int e = s.residual[(s.n-1)/2], cost = 0;
                for (int i = 0; i < s.n; ++i) cost += abs(s.residual[i]-e);
                GlobalCandidate t = prefix_cost(s.hist,s.n);
                CHECK(t.cost == cost && t.exposure == e && t.cost >= prev.cost);
                changes += phase >= 0 && prev.exposure != e;
                prev = t;
            }
            GlobalCandidate full = global_trial(first,last,d);
            CHECK(prev.cost == full.cost && prev.exposure == full.exposure);
        }
        CHECK(changes);
    }
}

/* S=100. Prefixes are visited in pilot order, independently of final cost. */
static void trace(int leader, int prefix, int rival, int late, bool stop)
{
    int exact[] = {leader,rival,late,1500};
    int lower[] = {leader,prefix,0,1400};
    MotionCosts observed = {INT_MAX,INT_MAX,0};
    for (int i = 0; i < 4; ++i) {
        CHECK(lower[i] <= exact[i]);
        bool prune = bounded_prune(lower[i],observed.best,100);
        if (i == 1) CHECK(prune == stop);
        if (!prune) rank_motion_cost(&observed,exact[i]);
        if (!observed.second) break;
    }
    qsort(exact,4,sizeof(int),ascending);
    bool accept = exact[0] == 0 ? exact[1] != 0 :
                  exact[0] <= 900 && exact[1]-exact[0] >= 200;
    CHECK(confident(observed.best,observed.second,100) == accept);
    if (accept) CHECK(observed.best == exact[0]);
}

static void ordered_costs(void)
{
    for (int i = -1; i <= 1; ++i) {
        trace(1200,1100+i,1100+i,900,i >= 0);
        trace(1200,1100,1150,900+i,true);
        trace(300,500+i,500+i,700,i >= 0);
    }
    trace(1200,901,1099,900,false);
    trace(1200,0,0,1,false);
    trace(1200,0,0,0,false);
    trace(0,0,1,20,false);
    trace(0,1,1,20,true);
    trace(300,100,300,400,false);
}

static void decisions(void)
{
    for (int i = -1; i <= 1; ++i) {
        CHECK(confident(900+i,1200,100) == (i <= 0));
        CHECK(confident(1,201+i,100) == (i >= 0));
    }
    CHECK(!confident(0,0,100) && confident(0,1,100) && !confident(5,5,100));
    CHECK(!can_prune(400,300,100) && can_prune(400,200,100));
    uint8_t a[H*STRIDE] = {0}, b[H*STRIDE] = {0};
    LocalInput first = {a,{W,H,RGB8,STRIDE,sizeof a},0}, last = {b,first.layout,2};
    ProgressWork work;
    GlobalEstimate g = progressive_search(first,last,false,&work);
    CHECK(!g.reliable && work.complete == 2 && work.skipped == 287);
    CHECK(work.pilot == 64*289 && work.replay == 128 && work.phases == 2*(N-64));
    CHECK(work.tests == 288 && !work.moves && !work.scanned);
    ProgressWork baseline, bounded;
    CHECK(!bounded_prune(2000,INT_MAX,100));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            b[y*STRIDE+3*x] = 60;
    GlobalEstimate old = progressive_search(first,last,true,&baseline);
    GlobalEstimate cap = bounded_search(first,last,&bounded);
    CHECK(!cap.reliable && !old.reliable && cap.costs.best == 60*N);
    CHECK(cap.d.x == -8 && cap.d.y == -8 && bounded.winner_at == 1);
    CHECK(bounded.complete == 1 && bounded.pruned == 288);
    CHECK(bounded.pilot == baseline.pilot && bounded.tests == baseline.tests && bounded.moves == baseline.moves);
    CHECK(bounded.replay == baseline.replay && bounded.phases < baseline.phases);
    memset(b,0,sizeof b);
    ProgressCost cost;
    CHECK(!progress_cost(W,H,UNIFORM_GRID,&work,&cost));
    CHECK(cost.comparisons == 64*289+2*N);
    ProgressWork bad = work;
    bad.phases++;
    CHECK(progress_cost(W,H,UNIFORM_GRID,&bad,&cost));
    bad = work;
    bad.replay = UINT64_MAX;
    CHECK(progress_cost(W,H,UNIFORM_GRID,&bad,&cost));
    CHECK(g.d.x == -8 && g.d.y == -8);
    int center = 9*STRIDE+3*11;
    a[center] = 1;
    g = progressive_search(first,last,false,&work);
    CHECK(!g.reliable && g.costs.ties == 289 && g.costs.best == 1);
    CHECK(g.d.x == -8 && g.d.y == -8 && work.complete == 289);
    CHECK(work.phases+work.replay == 289*N);
    CHECK(!progress_cost(W,H,UNIFORM_GRID,&work,&cost));
    CHECK(cost.comparisons == 289*(N+64));
    b[center] = 1;
    g = progressive_search(first,last,false,&work);
    CHECK(g.reliable && !g.d.x && !g.d.y && g.costs.best == 0);
    CHECK(work.winner_at > 12 && work.pilot+work.phases+work.replay > 3*289*N/10);
    g = progressive_search(first,last,true,&work);
    CHECK(g.reliable && work.complete == 1 && work.pruned == 288);
    CHECK(work.scanned == (W-16)*(H-16) && work.replay == work.pilot);
    CHECK(!progress_cost(W,H,EXTREMA_FIRST,&work,&cost));
    CHECK(cost.comparisons == 2*work.pilot+N-pilot(first.layout,g.d,extrema(first)).count);
}

static void reconstruction(bool bounded)
{
    enum { X=64, Y=48, P=3*X+4 };
    uint8_t first[Y*P] = {0}, last[Y*P] = {0}, rgb[3][Y*P] = {{0}}, map[3][X*Y] = {{0}};
    Layout l = {X,Y,RGB8,P,Y*P};
    LocalInput a = {first,l,0}, b = {last,l,2};
    LocalOutput out[3];
    Scratch s;
    SparseRun run;
    ProgressWork trace[2];
    CHECK(scratch_init(&s,X,Y));
    for (int i = 0; i < 3; ++i)
        out[i] = (LocalOutput){rgb[i],l,0,map[i],X*Y};
    for (int bad = 0; bad < 6; ++bad) {
        LocalInput invalid = b;
        LocalOutput saved = out[2];
        if (!bad) invalid.time_us = 1;
        if (bad == 1) --out[2].decision_bytes;
        if (bad == 2) invalid.layout.stride = 1;
        if (bad == 3) out[2].data = NULL;
        if (bad == 4) out[2].decision_bytes = SIZE_MAX;
        if (bad == 5) invalid.time_us = 0;
        SearchStats stats[2];
        CHECK(confidence_compare(&s,a,invalid,out,&run,trace,stats));
        CHECK(progressive_compare(&s,a,invalid,out,&run,trace));
        out[2] = saved;
        for (int i = 0; i < 3; ++i) {
            CHECK(!out[i].time_us);
            for (int j = 0; j < Y*P; ++j) CHECK(!rgb[i][j]);
            for (int j = 0; j < X*Y; ++j) CHECK(!map[i][j]);
        }
    }
    for (int scene = 0; scene < 5; ++scene) {
        memset(first,128,sizeof first);
        memset(last,128,sizeof last);
        if (scene < 2) {
            int x = scene ? 29 : 6;
            first[24*P+3*x] = last[24*P+3*(x+3)] = 155;
            first[17*P+48] = last[17*P+57] = 255;
        } else if (scene == 4) {
            for (int y = 0; y < Y; ++y)
                for (int x = 0; x < X; ++x)
                    last[y*P+3*x] = 127;
        } else {
            for (int y = 0; y < Y; ++y)
                for (int x = 0; x < X*3; ++x) {
                    int k = y*P+x;
                    first[k] = scene == 2 ? (x/3+y)%2*192+32 : 32+(x*17+y*23+x*y)%192;
                    last[k] = scene == 2 ? 256-first[k] : x < 9 ? 0 : first[k-9]+16;
                }
        }
        SearchStats stats[2], replay[2];
        if (bounded) CHECK(!confidence_compare(&s,a,b,out,&run,trace,stats));
        else CHECK(!progressive_compare(&s,a,b,out,&run,trace));
        GlobalEstimate f = run.motion[0];
        CHECK(f.reliable == (scene != 2 && scene != 4));
        if (scene == 4) {
            for (int j = 0; j < X*Y; ++j) CHECK(map[0][j] == FALLBACK);
            CHECK(!memcmp(first,rgb[0],3*X));
        }
        if (scene == 3) CHECK(map[0][0] == B_ONLY && map[0][X-1] == A_ONLY && run.used[0]);
        for (int i = 1; i <= 2; ++i) {
            GlobalEstimate g = run.motion[i];
            CHECK(f.reliable == g.reliable && run.used[0] == run.used[i]);
            if (f.reliable) CHECK(f.d.x == g.d.x && f.d.y == g.d.y &&
                                 f.exposure == g.exposure && f.costs.best == g.costs.best);
            CHECK(!memcmp(rgb[0],rgb[i],Y*P) && !memcmp(map[0],map[i],X*Y));
        }
        /* Poison the control and scratch. No reference or mask is an input. */
        s.global = (GlobalEstimate){.reliable=true,.d={7,-7}};
        memset(rgb[0],77,Y*P);
        memset(map[0],99,X*Y);
        ProgressWork again[2];
        memset(&run,0x55,sizeof run);
        if (bounded) CHECK(!confidence_compare(&s,a,b,out,&run,again,replay));
        else CHECK(!progressive_compare(&s,a,b,out,&run,again));
        for (int i = 0; i < 2; ++i) {
            CHECK(trace[i].phases == again[i].phases && trace[i].pilot == again[i].pilot);
            if (bounded) {
                CHECK(trace[i].tests == again[i].tests && trace[i].moves == again[i].moves);
                CHECK(trace[i].replay == again[i].replay && trace[i].reductions == again[i].reductions);
                CHECK(stats[i].rank == replay[i].rank && stats[i].cap_stops == replay[i].cap_stops);
                CHECK(!memcmp(stats[i].reached,replay[i].reached,sizeof stats[i].reached));
            }
            for (int y = 0; y < Y; ++y) {
                CHECK(!memcmp(rgb[0]+y*P,rgb[i+1]+y*P,3*X));
                CHECK(rgb[0][y*P+3*X] == 77);
            }
            CHECK(!memcmp(map[0],map[i+1],X*Y));
        }
        memset(rgb[0],0,Y*P);
    }
    scratch_free(&s);
}

int main(void)
{
    coverage();
    prefixes();
    ordered_costs();
    decisions();
    reconstruction(false);
    reconstruction(true);
    return 0;
}
