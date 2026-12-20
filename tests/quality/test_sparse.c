#include "sparse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"sparse check failed at %d: %s\n",__LINE__,#expr); \
    exit(EXIT_FAILURE); } } while (0)

static void coordinates(void)
{
    static const int phases[][8] = {
        {0,0,0,0,0,0,0,0}, {0,1,0,1,2,3,2,3},
        {0,2,3,2,0,3,2,1}, {1,0,0,3,2,0,1,2}
    };
    Layout l = {127,73,RGB8,388,388*73};
    for (int m = 0; m < 4; ++m) {
        int n = 0;
        for (int y = 0; y < 33; ++y)
            for (int x = 0; x < 60; ++x) {
                Shift p = sparse_position(l,m,x,y);
                int u = p.x-4-2*x, v = p.y-4-2*y;
                CHECK(u >= 0 && u <= 1 && v >= 0 && v <= 1);
                if (x < 4 && y < 2) CHECK(u+2*v == phases[m][4*y+x]);
                if (x == 59) CHECK(p.x == 122);
                if (y == 32) CHECK(p.y == 68);
                ++n;
                for (int i = 0; i < 289; ++i) {
                    Shift d = sparse_shift(i);
                    CHECK(d.x == i%17-8 && d.y == i/17-8);
                    int a = p.x-floor_half(d.x), b = p.y-floor_half(d.y);
                    CHECK(a >= 0 && a < 127 && b >= 0 && b < 73);
                    CHECK(a+d.x >= 0 && a+d.x < 127 && b+d.y >= 0 && b+d.y < 73);
                    CHECK(a == p.x+4-(d.x+8)/2 && b == p.y+4-(d.y+8)/2);
                    CHECK((size_t)(3*a+2) < l.stride && (size_t)(3*(a+d.x)+2) < l.stride);
                }
            }
        CHECK(n == 1980);
    }
}

static int compare_int(const void *a, const void *b)
{
    return *(const int *)a-*(const int *)b;
}

static void enumeration(void)
{
    enum { W = 20, H = 18, STRIDE = 67, N = 6*5*3 };
    uint8_t first[H*STRIDE], last[H*STRIDE];
    LocalInput a = {first,{W,H,RGB8,STRIDE,sizeof first},100}, b = {last,a.layout,102};
    for (int sign = -1; sign <= 1; ++sign) {
        memset(first,0xac,sizeof first);
        memset(last,0xbe,sizeof last);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W*3; ++x) {
                int k = y*STRIDE+x;
                first[k] = sign ? 40+(x*19+y*37+x*y)%160 : 128;
                last[k] = first[k]+sign*16;
            }
        GlobalCandidate full[289];
        global_view(a,b,true,full);
        int different = 0;
        for (int m = 0; m < 4; ++m) {
            Screen s;
            sparse_screen(a,b,m,&s);
            CHECK(s.support == 30);
            int best = 100000, second = best, ties = 0, winner = -1;
            for (int i = 0; i < 289; ++i) {
                int dx = i%17-8, dy = i/17-8;
                int residual[N], n = 0, cost = 0;
                for (int y = 0; y < 5; ++y)
                    for (int x = 0; x < 6; ++x) {
                        Shift p = sparse_position(a.layout,m,x,y);
                        int j = (p.y+4-(dy+8)/2)*STRIDE+3*(p.x+4-(dx+8)/2);
                        for (int c = 0; c < 3; ++c)
                            residual[n++] = last[j+c+dy*STRIDE+3*dx]-first[j+c];
                    }
                qsort(residual,N,sizeof(int),compare_int);
                int e = residual[N/2-1];
                for (int j = 0; j < N; ++j) cost += abs(residual[j]-e);
                CHECK(s.table[i].exposure == e && s.table[i].cost == cost);
                CHECK(cost <= full[i].cost);
                different += e != full[i].exposure;
                if (cost < best) {
                    winner = i;
                    second = best;
                    best = cost;
                    ties = 1;
                } else {
                    ties += cost == best;
                    if (cost < second) second = cost;
                }
            }
            GlobalEstimate g = s.direct;
            CHECK(g.d.x == winner%17-8 && g.d.y == winner/17-8);
            CHECK(g.costs.best == best && g.costs.second == second && g.costs.ties == ties);
            CHECK(g.exposure == sign*16 && best == 0 && g.reliable == (ties == 1));
            if (!sign) CHECK(ties == 289 && winner == 0);
        }
        if (sign) CHECK(different);
        for (int y = 0; y < H; ++y)
            for (int x = 3*W; x < STRIDE; ++x)
                CHECK(first[y*STRIDE+x] == 0xac && last[y*STRIDE+x] == 0xbe);
    }
}

typedef struct {
    int calls, order[FINALISTS], cost[289];
} Trials;

static GlobalCandidate simulated(void *context, int index)
{
    Trials *t = context;
    CHECK(t->calls < FINALISTS);
    t->order[t->calls++] = index;
    return (GlobalCandidate){index,t->cost[index]};
}

static void certification(void)
{
    /* 10 positions, S=30. */
    static const int cases[][5] = {
        {270,330,ACCEPTED,1,330}, {271,331,TOO_COSTLY,1,331},
        {270,329,INCONCLUSIVE,12,329}, {0,1,ACCEPTED,1,1},
        {0,0,AMBIGUOUS_ZERO,2,0}, {269,330,ACCEPTED,1,330}
    };
    for (size_t k = 0; k < sizeof cases/sizeof cases[0]; ++k) {
        Screen s = {0};
        Trials t = {0};
        for (int i = 0; i < 289; ++i)
            s.table[i].cost = t.cost[i] = cases[k][i != 0];
        Certificate r = certify(&s,10,simulated,&t);
        CHECK((int)r.verdict == cases[k][2] && t.calls == cases[k][3]);
        CHECK(r.bound == cases[k][4] && r.examined == t.calls);
        CHECK(r.rereads == 10u*t.calls && r.best.reliable == (r.verdict == ACCEPTED));
        for (int j = 0; j < t.calls; ++j) CHECK(t.order[j] == j);
    }
    Screen s = {0};
    Trials t = {0};
    for (int i = 0; i < 289; ++i) {
        s.table[i].cost = i < 13 ? 0 : 1;
        t.cost[i] = i ? 100 : 0;
    }
    Certificate r = certify(&s,10,simulated,&t);
    CHECK(r.verdict == INCONCLUSIVE && r.examined == 12 && r.bound == 0);
    CHECK(r.best.costs.best == 0 && r.best.costs.second == 100 && r.best.costs.ties == 1);
    s.table[12].cost = 1;
    t.calls = 0;
    r = certify(&s,10,simulated,&t);
    CHECK(r.verdict == ACCEPTED && r.examined == 12 && r.bound == 1);
    for (int i = 0; i < 289; ++i)
        s.table[i].cost = t.cost[i] = 100;
    t.calls = 0;
    s.table[288].cost = 0;
    s.table[113].cost = 1;
    t.cost[113] = 10;
    r = certify(&s,10,simulated,&t);
    CHECK(r.verdict == ACCEPTED && t.calls == 2 && t.order[0] == 288);
    CHECK(t.order[1] == 113 && r.best.exposure == 113 && r.best.costs.best == 10);
}

enum { W = 64, H = 48, PITCH = W*3+5 };
typedef struct {
    Scratch s;
    uint8_t data[PATHS+3][H*PITCH], maps[PATHS][W*H];
    LocalOutput out[PATHS];
    LocalInput a,b;
    SparseRun run;
} SparseScene;

static void init_scene(SparseScene *p)
{
    CHECK(scratch_init(&p->s,W,H));
    Layout l = {W,H,RGB8,PITCH,H*PITCH};
    memset(p->data,0xcd,sizeof p->data);
    memset(p->maps,0xec,sizeof p->maps);
    p->a = (LocalInput){p->data[0],l,100};
    p->b = (LocalInput){p->data[2],l,102};
    for (int i = 0; i < PATHS; ++i)
        p->out[i] = (LocalOutput){p->data[3+i],l,0,p->maps[i],W*H};
}

static void compare_scene(SparseScene *p)
{
    CHECK(!sparse_compare(&p->s,p->a,p->b,p->out,&p->run));
    for (int seed = 0; seed < 2; ++seed) {
        Certificate t = p->run.cert[seed];
        CHECK(289*p->run.support+t.rereads == 289*28*20+t.examined*56u*40u);
    }
    GlobalCandidate table[289];
    GlobalEstimate f = global_view(p->a,p->b,true,table);
    for (int i = 1; i < PATHS; ++i) {
        GlobalEstimate g = p->run.motion[i];
        bool verified = i == VERIFIED_0 || i == VERIFIED_1;
        if (verified && g.reliable) {
            CHECK(f.reliable && g.d.x == f.d.x && g.d.y == f.d.y);
            GlobalCandidate t = table[(g.d.y+8)*17+g.d.x+8];
            CHECK(g.costs.best == t.cost && g.exposure == t.exposure);
        }
        CHECK(p->out[i].time_us == 101);
        for (int y = 0; y < H; ++y) {
            for (int j = 3*W; j < PITCH; ++j) CHECK(p->out[i].data[y*PITCH+j] == 0xcd);
            for (int x = 0; x < W; ++x) {
                int k = y*W+x, offset = y*PITCH+3*x;
                bool local = p->s.blocks[y/8*p->s.cols+x/8].coarse.confidence == STRONG;
                if (local || p->maps[0][k] == STATIONARY || (verified && g.reliable)) {
                    CHECK(p->maps[i][k] == p->maps[0][k]);
                    CHECK(!memcmp(p->out[i].data+offset,p->out[0].data+offset,3));
                } else if (!g.reliable) {
                    CHECK(p->maps[i][k] == FALLBACK);
                    CHECK(!memcmp(p->out[i].data+offset,p->a.data+offset,3));
                }
            }
        }
    }
}

static void reconstruction(void)
{
    static SparseScene p;
    init_scene(&p);
    Scratch small;
    CHECK(scratch_init(&small,17,17));
    for (int j = 0; j < 4; ++j) {
        LocalInput b = p.b;
        LocalOutput out[PATHS];
        memcpy(out,p.out,sizeof out);
        if (!j) b.time_us = 101;
        if (j == 1) --out[PATHS-1].decision_bytes;
        if (j == 2) out[PATHS-1].layout.stride = 1;
        const char *error = sparse_compare(j == 3 ? &small : &p.s,p.a,b,out,&p.run);
        CHECK(error && (j != 3 || strstr(error,"budget")));
        for (int i = 0; i < PATHS; ++i) {
            CHECK(!out[i].time_us);
            for (int k = 0; k < H*PITCH; ++k) CHECK(p.out[i].data[k] == 0xcd);
            for (int k = 0; k < W*H; ++k) CHECK(p.maps[i][k] == 0xec);
        }
    }
    scratch_free(&small);
    for (int shift = 2; shift <= 3; ++shift) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W*3; ++x) {
                int j = y*PITCH+x;
                p.data[0][j] = 32+(x*17+y*23+x*y)%192;
                p.data[2][j] = x < 3*shift ? 0 : p.data[0][j-3*shift]+(shift == 3 ? 16 : 0);
            }
        compare_scene(&p);
        if (shift == 2) CHECK(p.s.blocks[p.s.cols+1].coarse.confidence == STRONG);
        if (shift == 3)
            for (int i = VERIFIED_0; i < PATHS; i += 2) {
                CHECK(p.run.motion[i].reliable && p.run.used[i]);
                CHECK(p.maps[i][0] == B_ONLY && p.maps[i][W-1] == A_ONLY);
                CHECK(p.maps[i][W/2] == MATCHED);
            }
    }
    static SparseScene other;
    init_scene(&other);
    memcpy(other.data[0],p.data[0],H*PITCH);
    memcpy(other.data[2],p.data[2],H*PITCH);
    memset(other.data[1],0,H*PITCH);
    memset(other.maps[0],1,W*H);
    other.s.global = (GlobalEstimate){.reliable=true,.d={-7,7}};
    compare_scene(&other);
    for (int i = 1; i < PATHS; ++i) {
        GlobalEstimate a = p.run.motion[i], b = other.run.motion[i];
        CHECK(a.d.x == b.d.x && a.d.y == b.d.y && a.exposure == b.exposure);
        CHECK(a.reliable == b.reliable && a.costs.best == b.costs.best);
        CHECK(!memcmp(p.maps[i],other.maps[i],W*H));
        CHECK(!memcmp(p.out[i].data,other.out[i].data,H*PITCH));
    }
    scratch_free(&other.s);
    scratch_free(&p.s);
}

static void focused(void)
{
    static SparseScene p;
    init_scene(&p);
    LocalOutput frames[3];
    for (int i = 0; i < 3; ++i)
        frames[i] = (LocalOutput){p.data[i],p.a.layout,100+i,NULL,0};
    int hidden = 0;
    for (int id = 0; id < FOCUSED_CASES; ++id) {
        sparse_fixture(frames,id);
        compare_scene(&p);
        GlobalEstimate f = p.run.motion[0];
        if (id < 4) {
            int x = W/2+id%2, y = H/2+id/2, k = y*PITCH+3*x;
            CHECK(p.data[0][k] == 224 && p.data[2][k+9] == 224);
            CHECK(p.data[1][k] == 128 && p.data[1][k+3] == 176);
            CHECK(p.data[1][k+6] == 176 && p.data[1][k+9] == 128);
            CHECK(f.reliable && f.d.x == 3 && !f.d.y && !f.costs.best);
            for (int m = VERIFIED_0; m < PATHS; m += 2) {
                CHECK(!p.run.motion[m].reliable && p.run.cert[(m-2)/2].examined == 12);
                int j = y*W+x+3;
                if (p.maps[0][j] == MATCHED && p.maps[m][j] == FALLBACK &&
                    !memcmp(p.out[0].data+k+9,p.out[m].data+k+9,3)) ++hidden;
            }
        } else if (id == PERIODIC_CONTROL) {
            CHECK(!f.reliable && f.costs.ties == 144 && p.data[1][0] == 128);
            CHECK(p.run.cert[0].verdict == AMBIGUOUS_ZERO);
        } else {
            int k = H/2*PITCH+3*(W/2+1);
            CHECK(p.data[1][k+3] == (p.data[2][k+3]+225)/2);
            CHECK(p.data[1][k+6] == 224 && p.data[1][0] == p.data[0][0]);
            CHECK(f.reliable && !f.d.x && !f.d.y);
        }
    }
    CHECK(hidden > 0);
    scratch_free(&p.s);
}

int main(void)
{
    focused();
    reconstruction();
    certification();
    enumeration();
    coordinates();
    return 0;
}
