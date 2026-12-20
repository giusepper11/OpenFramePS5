#include "shared.h"
#include "sparse.h"
#include "progressive.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "half global check failed at line %d: %s\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); } } while (0)

enum { FIRST, TRUTH, LAST, FULL, REDUCED, IMAGES = FULL+PATHS };
typedef struct {
    Scratch scratch;
    GlobalEstimate global[PATHS];
    unsigned support[2];
    LocalOutput image[IMAGES];
    unsigned clipped[3];
} Pair;

static const Shift shifts[] = {
    {0,0}, {2,0}, {3,0}, {-3,0}, {0,-2}, {0,-3}, {2,-2}, {3,-3}
};

static uint8_t *at(LocalOutput i, int x, int y)
{
    return i.data + y*i.layout.stride + CHANNELS*x;
}

/* Procedural padding extends beyond every translated frame edge. */
static int latent(int id, int x, int y, int c)
{
    if (id >= 13) {
        int u = x+16+(id-13)%2;
        int band = id <= 14 ? u+y+16 : u/2;
        return band%2 ? 223 : 32;
    }
    uint32_t v = (x+16)*0x9e3779b1u ^ (y+16)*0x85ebca77u ^ c*0xc2b2ae35u;
    v = (v ^ (v >> 16))*0x7feb352du;
    return 32 + (v ^ (v >> 15))%192;
}

static int exposure(int id)
{
    static const int offsets[] = {16,-16,96,-96};
    return id >= 9 && id <= 12 ? offsets[id-9] : 0;
}

static Shift displacement(int id)
{
    return shifts[id <= 8 ? id-1 : 2];
}

static void fixture(Pair *p, int id)
{
    Shift d = displacement(id);
    memset(p->clipped,0,sizeof p->clipped);
    for (int t = FIRST; t <= LAST; ++t) {
        LocalOutput im = p->image[t];
        for (int y = 0; y < im.layout.height; ++y)
            for (int x = 0; x < im.layout.width; ++x) {
                int u = 2*x-t*d.x, v = 2*y-t*d.y;
                int left = (u+32)/2-16, top = (v+32)/2-16;
                int right = left + (u != 2*left), bottom = top + (v != 2*top);
                for (int c = 0; c < CHANNELS; ++c) {
                    int sum = latent(id,left,top,c) + latent(id,right,top,c) +
                              latent(id,left,bottom,c) + latent(id,right,bottom,c);
                    int value = (sum+2)/4 + t*exposure(id)/2;
                    p->clipped[t] += value < 0 || value > 255;
                    at(im,x,y)[c] = value < 0 ? 0 : value > 255 ? 255 : value;
                }
            }
    }
}

static void translation_controls(Pair *p)
{
    LocalOutput a = p->image[FIRST], r = p->image[TRUTH];
    for (int id = 1; id <= 8; ++id) {
        fixture(p,id);
        Shift d = shifts[id-1];
        for (int t = TRUTH; t <= LAST; ++t) {
            if (t == TRUTH && (d.x%2 || d.y%2)) continue;
            for (int y = 0; y < a.layout.height; ++y)
                for (int x = 0; x < a.layout.width; ++x) {
                    int i = x-t*d.x/2, j = y-t*d.y/2;
                    if (i >= 0 && j >= 0 && i < a.layout.width && j < a.layout.height)
                        CHECK(!memcmp(at(p->image[t],x,y),at(a,i,j),CHANNELS));
                }
        }
        if (id == 3) CHECK(*at(r,4,4) == 162); /* (186+138)/2 */
        if (id == 4) CHECK(*at(r,4,4) == 64);  /* (69+59)/2 */
        if (id == 6) CHECK(*at(r,4,4) == 77);  /* (65+89)/2 */
        if (id == 8) CHECK(*at(r,4,4) == 168); /* (204+220+148+99)/4 */
    }
}

static void exposure_controls(Pair *p)
{
    for (int id = 9; id <= 12; ++id) {
        fixture(p,id);
        int e = exposure(id);
        CHECK(!p->clipped[FIRST]);
        CHECK((p->clipped[LAST] > 0) == (id >= 11));
        CHECK((p->clipped[TRUTH] > 0) == (id >= 11));
        CHECK(*at(p->image[TRUTH],4,4) == 162+e/2);
        CHECK(*at(p->image[TRUTH],5,4) == 108+e/2); /* 107.5 rounds up */
        CHECK(*at(p->image[LAST],6,4) == 138+e);
    }
}

static LocalInput view(LocalOutput i)
{
    return (LocalInput){i.data,i.layout,i.time_us};
}

/* 127x73 has a single remaining column and row. */
static void phase_controls(Pair *p)
{
    LocalInput half = p->scratch.half[0];
    for (int id = 13; id <= 16; ++id) {
        fixture(p,id);
        scaled_reduce(view(p->image[FIRST]),half);
        for (int y = 0; y < 36; ++y)
            for (int x = 0; x < 63; ++x)
                CHECK(*texel(half,x,y) == (id == 15 ? (x%2 ? 223 : 32) : 128));
        CHECK(*texel(half,63,0) == (id <= 14 ? 128 : 223));
        CHECK(*texel(half,0,36) == (id == 15 ? 32 : 128));
        CHECK(*texel(half,63,36) == (id == 13 ? 32 : 223));
        scaled_reduce(view(p->image[LAST]),half);
        CHECK(*texel(half,0,0) == (id == 16 ? 223 : 128));
    }
}

static void setup(Pair *p, int w, int h, int paths)
{
    *p = (Pair){0};
    CHECK(scratch_init(&p->scratch,w,h));
    size_t stride = CHANNELS*w+7, bytes = stride*h;
    for (int t = 0; t < FULL+paths; ++t) {
        p->image[t] = (LocalOutput){calloc(bytes,1),{w,h,RGB8,stride,bytes},
                                    100+t,calloc(w*h,1),w*h};
        CHECK(p->image[t].data && p->image[t].decisions);
    }
}

static void cleanup(Pair *p)
{
    scratch_free(&p->scratch);
    for (int t = 0; t < IMAGES; ++t) {
        free(p->image[t].data);
        free(p->image[t].decisions);
    }
}

static const char *predict_pair(Scratch *s, LocalInput a, LocalInput b, LocalOutput out[2],
                           GlobalEstimate global[2], unsigned support[2])
{
    const char *error = scaled_prepare(s,a,b,out,2);
    if (error) return error;
    global[0] = global_view(a,b,true,NULL);
    support[0] = (s->width-2*MARGIN)*(s->height-2*MARGIN);
    global[1] = reduced_global(s->half[0],s->half[1],support+1);
    for (int y = 0; y < s->height; y += BLOCK)
        for (int x = 0; x < s->width; x += BLOCK) {
            ScaledBlock *k = s->blocks + (y/BLOCK)*s->cols + x/BLOCK;
            for (int m = 0; m < 2; ++m)
                render_block(a,b,x,y,global[m],k,HALF_SEARCH,out[m],s->counts[m],&s->rescues[m]);
        }
    return NULL;
}

static void run_pair(Pair *p)
{
    CHECK(!predict_pair(&p->scratch,view(p->image[FIRST]),view(p->image[LAST]),
                   p->image+FULL,p->global,p->support));
}

static void estimate_controls(Pair *p, int id)
{
    GlobalEstimate f = p->global[0], r = p->global[1];
    Shift d = displacement(id);
    CHECK(!(r.d.x%2) && !(r.d.y%2));
    if (id <= 10) {
        CHECK(f.d.x == d.x && f.d.y == d.y && f.exposure == exposure(id));
        CHECK(f.reliable && f.costs.best == 0 && f.costs.ties == 1);
    }
    if (id >= 13) {
        CHECK(!f.reliable && !r.reliable && f.costs.ties > 1 && r.costs.ties > 1);
        CHECK(f.costs.best == f.costs.second && r.costs.best == r.costs.second);
    }
}

/* Recompute each compensated cost over the same midpoint rectangle.
 * Use positive biased division for signed floor, independent of floor_half. */
static void support_control(LocalInput a, LocalInput b)
{
    GlobalCandidate candidates[MOTION_CANDIDATES];
    global_view(a,b,true,candidates);
    int n = 0;
    for (int dy = -8; dy <= 8; ++dy)
        for (int dx = -8; dx <= 8; ++dx) {
            GlobalCandidate trial = candidates[n++];
            int cost = 0;
            for (int y = 4; y < a.layout.height-4; ++y)
                for (int x = 4; x < a.layout.width-4; ++x) {
                    int i = x+4-(dx+8)/2, j = y+4-(dy+8)/2;
                    for (int c = 0; c < CHANNELS; ++c)
                        cost += abs(texel(b,i+dx,j+dy)[c]-texel(a,i,j)[c]-trial.exposure);
                }
            CHECK(cost == trial.cost);
        }
    CHECK(n == MOTION_CANDIDATES);
}

static void withheld_control(Pair *p)
{
    Pair other;
    setup(&other,127,73,2);
    fixture(p,9);
    fixture(&other,9);
    memset(other.image[TRUTH].data,0,other.image[TRUTH].layout.bytes);
    memset(other.image[TRUTH].decisions,0xff,other.image[TRUTH].decision_bytes);
    other.scratch.global = (GlobalEstimate){.d = {-8,8},.reliable = true};
    run_pair(p);
    run_pair(&other);
    CHECK(other.scratch.global.d.x == -8 && other.scratch.global.d.y == 8);
    CHECK(p->support[0] == 119*65 && p->support[1] == 56*29);
    support_control(view(p->image[FIRST]),view(p->image[LAST]));
    support_control(p->scratch.half[0],p->scratch.half[1]);
    for (int m = 0; m < 2; ++m) {
        GlobalEstimate a = p->global[m], b = other.global[m];
        CHECK(a.d.x == b.d.x && a.d.y == b.d.y && a.exposure == b.exposure &&
              a.costs.best == b.costs.best && a.costs.second == b.costs.second &&
              a.costs.ties == b.costs.ties && a.reliable == b.reliable);
        LocalOutput i = p->image[FULL+m], j = other.image[FULL+m];
        CHECK(!memcmp(i.data,j.data,i.layout.bytes));
        CHECK(!memcmp(i.decisions,j.decisions,i.decision_bytes));
    }
    cleanup(&other);
}

static void invalid_controls(Pair *p)
{
    LocalInput a = view(p->image[FIRST]), b = view(p->image[LAST]);
    for (int n = 0; n < 6; ++n) {
        LocalOutput out[] = {p->image[FULL],p->image[REDUCED]};
        LocalInput bad = b;
        switch (n) {
        case 0: bad.layout.stride = 1; break;
        case 1: bad.time_us = a.time_us+1; break;
        case 2: bad.time_us = a.time_us-1; break;
        case 3: out[1].layout.bytes = 1; break;
        case 4: --out[1].decision_bytes; break;
        case 5: out[1].decisions = NULL; break;
        }
        CHECK(predict_pair(&p->scratch,a,bad,out,p->global,p->support));
        for (int m = 0; m < 2; ++m) {
            LocalOutput i = p->image[FULL+m];
            CHECK(out[m].time_us == i.time_us);
            for (size_t j = 0; j < i.layout.bytes; ++j) CHECK(!i.data[j]);
            for (size_t j = 0; j < i.decision_bytes; ++j) CHECK(!i.decisions[j]);
        }
    }
}

enum Route { STILL_ROUTE, LOCAL_PAIR, LOCAL_A, LOCAL_B, GLOBAL_BOTH, GLOBAL_A, GLOBAL_B,
             REPEAT_A, ROUTES };

static enum Route route(Pair *p, int m, int x, int y)
{
    Scratch *s = &p->scratch;
    LocalOutput im = p->image[FULL+m];
    Decision decision = im.decisions[y*s->width+x];
    BlockEstimate k = s->blocks[(y/BLOCK)*s->cols+x/BLOCK].coarse;
    bool local = k.confidence == STRONG;
    GlobalEstimate g = p->global[m];
    uint8_t *a = at(p->image[FIRST],x,y), *rgb = at(im,x,y);
    bool still = !memcmp(a,at(p->image[LAST],x,y),CHANNELS);
    if (still || local) {
        CHECK(decision == p->image[FULL].decisions[y*s->width+x]);
        CHECK(!memcmp(rgb,at(p->image[FULL],x,y),CHANNELS));
    }
    if (still) {
        CHECK(decision == STATIONARY && !memcmp(rgb,a,CHANNELS));
        return STILL_ROUTE;
    }
    Shift d = local ? k.d : g.d;
    int u = 2*x, v = 2*y, right = 2*(s->width-1), bottom = 2*(s->height-1);
    bool first = u-d.x >= 0 && u-d.x <= right && v-d.y >= 0 && v-d.y <= bottom;
    bool last = u+d.x >= 0 && u+d.x <= right && v+d.y >= 0 && v+d.y <= bottom;
    if ((!local && !g.reliable) || (!first && !last)) {
        CHECK(decision == FALLBACK && !memcmp(rgb,a,CHANNELS));
        return REPEAT_A;
    }
    CHECK(decision == (first && last ? MATCHED : first ? A_ONLY : B_ONLY));
    if (local) return first && last ? LOCAL_PAIR : first ? LOCAL_A : LOCAL_B;
    CHECK(g.costs.ties == 1);
    return first && last ? GLOBAL_BOTH : first ? GLOBAL_A : GLOBAL_B;
}

static void reconstruction_controls(Pair *p)
{
    unsigned seen[ROUTES] = {0};
    for (int id = 1; id <= 16; ++id) {
        fixture(p,id);
        run_pair(p);
        estimate_controls(p,id);
        for (int m = 0; m < 2; ++m) {
            CHECK(p->image[FULL+m].time_us == 101);
            for (int y = 0; y < 73; ++y)
                for (int x = 0; x < 127; ++x) {
                    enum Route r = route(p,m,x,y);
                    ++seen[r];
                    if (id == 13) CHECK(r == REPEAT_A);
                    if (id == 9 && !m) {
                        CHECK(r == (x < 2 ? GLOBAL_B : x >= 125 ? GLOBAL_A : GLOBAL_BOTH));
                        CHECK(!memcmp(at(p->image[FULL],x,y),at(p->image[TRUTH],x,y),CHANNELS));
                    }
                }
        }
    }
    CHECK(seen[STILL_ROUTE] && seen[LOCAL_PAIR] && seen[REPEAT_A]);
    CHECK(seen[GLOBAL_BOTH] && seen[GLOBAL_A] && seen[GLOBAL_B]);
}

static void score_controls(void);

void half_global_controls(void)
{
    score_controls();
    Pair p;
    setup(&p,127,73,2);
    invalid_controls(&p);
    translation_controls(&p);
    exposure_controls(&p);
    phase_controls(&p);
    withheld_control(&p);
    reconstruction_controls(&p);
    cleanup(&p);
}

/* At most 1280*720*3*255 absolute error per frame, within signed int. */
typedef struct {
    int full, reduced, better, worse, equal, changed, gain, loss;
} PairScore;

static int error(const uint8_t *rgb, const uint8_t *ref)
{
    return abs(rgb[0]-ref[0])+abs(rgb[1]-ref[1])+abs(rgb[2]-ref[2]);
}

static void record(PairScore *s, int f, int r, bool changed)
{
    s->full += f;
    s->reduced += r;
    s->changed += changed;
    if (r < f) {
        ++s->better;
        s->gain += r-f;
    } else if (r > f) {
        ++s->worse;
        s->loss += r-f;
    } else ++s->equal;
}

static int pixels(PairScore s)
{
    return s.better+s.worse+s.equal;
}

static void add_score(PairScore *total, PairScore s)
{
    CHECK(s.reduced-s.full == s.gain+s.loss);
    CHECK(s.changed >= s.better+s.worse && s.changed <= pixels(s));
    total->full += s.full;
    total->reduced += s.reduced;
    total->better += s.better;
    total->worse += s.worse;
    total->equal += s.equal;
    total->changed += s.changed;
    total->gain += s.gain;
    total->loss += s.loss;
}

static void reconcile(PairScore a, PairScore b)
{
    CHECK(a.full == b.full && a.reduced == b.reduced && a.changed == b.changed);
    CHECK(a.better == b.better && a.worse == b.worse && a.equal == b.equal);
    CHECK(a.gain == b.gain && a.loss == b.loss);
}

static void print_score(PairScore s, bool sparse)
{
    printf(" pixels=%d full=%d %s=%d delta=%+d better=%d worse=%d equal=%d"
           " changed=%d gain=%+d loss=%+d\n",pixels(s),s.full,sparse ? "candidate" : "reduced",
           s.reduced,s.reduced-s.full,
           s.better,s.worse,s.equal,s.changed,s.gain,s.loss);
}

static void print_estimate(GlobalEstimate g, unsigned support, Shift d, int e)
{
    printf(" vector=%d,%d error=%+d,%+d exposure=%+d exposure_error=%+d"
           " support=%u best=%d second=%d ties=%d reliable=%d\n",
           g.d.x,g.d.y,g.d.x-d.x,g.d.y-d.y,g.exposure,g.exposure-e,
           support,g.costs.best,g.costs.second,g.costs.ties,g.reliable);
}

typedef struct {
    const SparseRun *run;
    const uint8_t *mask;
    int path;
    bool exact;
} Comparison;

static bool same_motion(GlobalEstimate a, GlobalEstimate b)
{
    return a.d.x == b.d.x && a.d.y == b.d.y && a.exposure == b.exposure &&
           a.reliable == b.reliable;
}

static bool is_global(enum Route r)
{
    return r >= GLOBAL_BOTH && r <= GLOBAL_B;
}

static bool missed_rescue(enum Route from, enum Route to)
{
    return is_global(from) && !is_global(to);
}

static int report_pair(Pair *p, int id, const Comparison *comparison)
{
    static const char *names[] = {"stationary","local-both","local-A","local-B",
                                  "global-both","global-A","global-B","fallback"};
    Scratch *s = &p->scratch;
    int w = s->width, h = s->height;
    PairScore frame = {0}, regions[2] = {0}, transitions[ROUTES][ROUTES] = {0};
    PairScore layers[LAYER_COUNT] = {0};
    int path = comparison ? comparison->path : 1;
    LocalOutput f = p->image[FULL], r = p->image[FULL+path], ref = p->image[TRUTH];
    unsigned missed = 0, incorrect = 0, hidden = 0, fallback = 0;
    unsigned mismatches = 0;
    bool same = same_motion(p->global[0],p->global[path]);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int a = error(at(f,x,y),at(ref,x,y)), b = error(at(r,x,y),at(ref,x,y));
            bool changed = memcmp(at(f,x,y),at(r,x,y),CHANNELS) != 0;
            bool border = x < 8 || x >= w-8 || y < 8 || y >= h-8;
            enum Route from = route(p,0,x,y), to = route(p,path,x,y);
            mismatches += from != to;
            if (missed_rescue(from,to)) {
                ++missed;
                hidden += !changed;
            }
            incorrect += is_global(to) && (!is_global(from) || !same);
            fallback += to == REPEAT_A;
            if (comparison && comparison->mask)
                record(&layers[comparison->mask[y*w+x]],a,b,changed);
            record(&frame,a,b,changed);
            record(&regions[border],a,b,changed);
            record(&transitions[from][to],a,b,changed);
        }

    const unsigned *rescues = comparison ? comparison->run->used : s->rescues;
    if (comparison) {
        printf(" used=%u/%u missed=%u hidden=%u incorrect=%u fallback=%u",
               rescues[0],rescues[path],missed,hidden,incorrect,fallback);
        if (comparison->exact) {
            printf(" route_mismatch=%u",mismatches);
            CHECK(!mismatches && !frame.changed && !missed && !incorrect);
        } else if (path == VERIFIED_0 || path == VERIFIED_1) {
            CHECK(!incorrect);
            if (p->global[path].reliable) CHECK(!frame.changed && !missed);
        }
    } else {
        Shift d = displacement(id);
        printf("stress %dx%d case=%d D=%d,%d E=%+d texture=%s phase=%d clipped_ref=%u"
               " clipped_B=%u global_used=%u/%u",w,h,id,d.x,d.y,exposure(id),
               id <= 12 ? "hash" : id <= 14 ? "checker" : "stripes",
               id >= 13 ? (id-13)%2 : 0,p->clipped[TRUTH],p->clipped[LAST],
               rescues[0],rescues[1]);
    }
    print_score(frame,comparison != NULL);
    PairScore areas = {0}, routes = {0};
    CHECK(pixels(frame) == w*h && pixels(regions[0]) == (w-16)*(h-16));
    for (int m = 0; m < 2; ++m) {
        if (!comparison) {
            printf("  scale=%s",m ? "reduced" : "full");
            print_estimate(p->global[m],p->support[m],displacement(id),exposure(id));
        }
        printf("  region=%s",m ? "border" : "interior");
        print_score(regions[m],comparison != NULL);
        add_score(&areas,regions[m]);
    }
    unsigned used[2] = {0};
    for (int i = 0; i < ROUTES; ++i)
        for (int j = 0; j < ROUTES; ++j) {
            PairScore t = transitions[i][j];
            if (!pixels(t)) continue;
            if (i >= GLOBAL_BOTH && i <= GLOBAL_B) used[0] += pixels(t);
            if (j >= GLOBAL_BOTH && j <= GLOBAL_B) used[1] += pixels(t);
            printf("  transition=%s->%s",names[i],names[j]);
            print_score(t,comparison != NULL);
            add_score(&routes,t);
        }
    CHECK(used[0] == rescues[0] && used[1] == rescues[path]);
    if (comparison && comparison->mask) {
        PairScore partition = {0};
        for (int i = 0; i < LAYER_COUNT; ++i) {
            if (!pixels(layers[i])) continue;
            printf("  layer=%s",i ? scaled_regions[i] : "other");
            print_score(layers[i],true);
            add_score(&partition,layers[i]);
        }
        reconcile(frame,partition);
    }
    reconcile(frame,areas);
    reconcile(frame,routes);
    return frame.reduced-frame.full;
}

static bool worse(int delta, int id, int worst, int winner)
{
    return delta > worst || (delta == worst && id < winner);
}

void half_global_suite(int w, int h)
{
    Pair p;
    setup(&p,w,h,2);
    int worst = 0, winner = 0;
    for (int id = 1; id <= 16; ++id) {
        fixture(&p,id);
        run_pair(&p);
        estimate_controls(&p,id);
        int delta = report_pair(&p,id,NULL);
        if (!winner || worse(delta,id,worst,winner)) {
            winner = id;
            worst = delta;
        }
    }
    printf("stress %dx%d worst case=%d delta=%+d\n",w,h,winner,worst);
    cleanup(&p);
}

static void score_controls(void)
{
    CHECK(missed_rescue(GLOBAL_BOTH,REPEAT_A));
    uint8_t a[] = {1,0,0}, b[] = {0,1,0}, ref[] = {0,0,0};
    PairScore s = {0};
    record(&s,error(a,ref),error(b,ref),memcmp(a,b,CHANNELS) != 0);
    CHECK(s.changed == 1 && s.equal == 1 && !s.gain && !s.loss);
    record(&s,9,2,true);
    record(&s,3,8,true);
    CHECK(s.gain == -7 && s.loss == 5 && s.reduced-s.full == -2);
    CHECK(worse(5,1,5,2) && !worse(5,2,5,1) && worse(6,2,5,1));
}

static const char *suite_name(int index)
{
    return index <= 16 ? "stress" : index <= 40 ? "layer" : "focus";
}

static int case_number(int index)
{
    return index <= 16 ? index : index <= 40 ? 1+(index-17)/2 : index-40;
}

static int mirror(int index)
{
    return index > 16 && index <= 40 && (index-17)%2;
}

static bool differs(GlobalEstimate a, GlobalEstimate b)
{
    return !same_motion(a,b) || a.costs.ties != b.costs.ties;
}

static void sparse_row(GlobalEstimate g)
{
    printf(" vector=%d,%d exposure=%d reliable=%d best=%d",g.d.x,g.d.y,
           g.exposure,g.reliable,g.costs.best);
}

/* Construct the -8,-8 pilot independently in B coordinates. */
static void adversary(Pair *p, int id)
{
    enum { W=127, H=73, N=(W-8)*(H-8) };
    CHECK(p->scratch.width == W && p->scratch.height == H);
    LocalOutput a = p->image[FIRST], b = p->image[LAST];
    if (!id) {
        fixture(p,1);
        for (int c = 0; c < 3; ++c)
            for (int high = 0; high < 2; ++high) {
                int u = 8, v = 8;
                for (int y = 8; y < H-8; ++y)
                    for (int x = 8; x < W-8; ++x) {
                        int diff = at(a,x,y)[c]-at(a,u,v)[c];
                        if (high ? diff > 0 : diff < 0) { u = x; v = y; }
                    }
                memcpy(at(b,u-8,v-8),at(a,u,v),3);
            }
        for (int j = 1; j < 16; j += 2)
            for (int i = 1; i < 16; i += 2) {
                int x = i*(W-8)/16, y = j*(H-8)/16;
                memcpy(at(b,x,y),at(a,x+8,y+8),3);
            }
        Shift first = {-8,-8};
        Pilot q = pilot(a.layout,first,extrema(view(a)));
        for (int i = 0; i < q.count; ++i) {
            int x = q.point[i].x, y = q.point[i].y;
            CHECK(!memcmp(at(a,x+4,y+4),at(b,x-4,y-4),3));
        }
        CHECK(global_trial(view(a),view(b),first).cost > 27*N);
        GlobalEstimate g = global_view(view(a),view(b),true,NULL);
        CHECK(g.reliable && !g.d.x && !g.d.y);
    } else {
        const uint8_t colors[][3] = {{128,128,128},{127,128,129},{115,128,142}};
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                memcpy(at(a,x,y),colors[0],3);
                memcpy(at(p->image[TRUTH],x,y),colors[0],3);
                memcpy(at(b,x,y),colors[id],3);
            }
        for (int i = 0; i < 289; ++i) {
            GlobalCandidate t = global_trial(view(a),view(b),sparse_shift(i));
            CHECK(!t.exposure && t.cost == (id == 1 ? 2 : 27)*N);
        }
    }
}

static void report_search(SearchStats s, ProgressWork t, ProgressCost c, ProgressCost base,
                          unsigned base_skipped,
                          GlobalEstimate g, GlobalEstimate f)
{
    uint64_t visits = t.pilot+t.replay+t.phases;
    int64_t delta = (int64_t)visits-(int64_t)base.comparisons;
    int64_t bytes = (int64_t)(c.reads+c.writes)-(int64_t)(base.reads+base.writes);
    unsigned phases = 0;
    for (int j = 0; j < 64; ++j) {
        CHECK(s.reached[j] >= t.complete);
        if (j) CHECK(s.reached[j] <= s.reached[j-1]);
        phases += s.reached[j];
    }
    /* All 64 phases are nonempty on the three measured extents. */
    CHECK(t.reductions == 289+289-t.skipped+phases);
    CHECK(s.depth == 64 && s.cap_stops <= t.pruned && s.rank <= 289-t.skipped);
    CHECK(delta == base.margin-c.margin);
    CHECK(bytes == 32*delta+4088*((int64_t)c.reductions-(int64_t)base.reductions)
          +2044*((int64_t)base_skipped-t.skipped));
    printf(" first=%d rank=%u changes=%u cap=%u before_change=%u opportunities=%u"
           " depth=%u leader_diff=%d blocks=%" PRIu64 " visits_delta=%+" PRId64
           " bytes_delta=%+" PRId64 " increase=%d reached=",
           s.first_cost,s.rank,s.changes,s.cap_stops,s.before_change,s.opportunities,
           s.depth,!same_motion(g,f) || g.costs.best != f.costs.best,c.blocks,delta,bytes,
           delta > 0 || bytes > 0);
    for (int j = 0; j < 64; ++j) printf("%s%u",j ? "," : "",s.reached[j]);
}

static void progressive_pair(Pair *p, int index, const uint8_t *mask, bool bounded, int control)
{
    SparseRun run;
    ProgressWork work[2];
    int w = p->scratch.width, h = p->scratch.height;
    SearchStats stats[2];
    ProgressCost base = {0};
    LocalInput a = view(p->image[FIRST]), b = view(p->image[LAST]);
    if (bounded) {
        CHECK(!confidence_compare(&p->scratch,a,b,p->image+FULL,&run,work,stats));
        CHECK(work[0].pilot == work[1].pilot && work[0].tests == work[1].tests &&
              work[0].moves == work[1].moves);
    } else CHECK(!progressive_compare(&p->scratch,a,b,p->image+FULL,&run,work));
    memcpy(p->global,run.motion,sizeof p->global);
    GlobalEstimate f = run.motion[0];
    ProgressCost full;
    CHECK(!progress_cost(w,h,EXACT_FULL,NULL,&full));
    printf("%s %dx%d suite=%s case=%d flip=%d comparisons=%" PRIu64
           " traffic=%" PRIu64,bounded ? "confidence" : "progressive",w,h,
           control >= 0 ? "adversary" : suite_name(index),
           control >= 0 ? control+1 : case_number(index),mirror(index),
           full.comparisons,full.reads+full.writes);
    sparse_row(f);
    printf(" second=%d ties=%d\n",f.costs.second,f.costs.ties);
    for (int i = 1; i <= 2; ++i) {
        ProgressWork t = work[i-1];
        ProgressCost c;
        CHECK(!progress_cost(w,h,!bounded && i == 1 ? UNIFORM_GRID : EXTREMA_FIRST,&t,&c));
        CHECK(c.comparisons == t.pilot+t.replay+t.phases);
        GlobalEstimate g = run.motion[i];
        bool mismatch = f.reliable != g.reliable ||
            (f.reliable && (!same_motion(f,g) || f.costs.best != g.costs.best));
        printf("  path=%s",bounded ? (i == 1 ? "extrema" : "bounded") :
                                      (i == 1 ? "uniform" : "extrema"));
        sparse_row(g);
        printf(" mismatch=%d observed_ties=%d complete=%u pruned=%u skipped=%u winner_at=%u",
               mismatch,g.costs.ties,t.complete,t.pruned,t.skipped,t.winner_at);
        if (t.complete > 1) printf(" observed_second=%d",g.costs.second);
        printf(" pilot=%" PRIu64 " replay=%" PRIu64 " phases=%" PRIu64 " largest=%" PRIu64
               " reductions=%" PRIu64 " tests=%" PRIu64 " moves=%" PRIu64 " scanned=%" PRIu64,
               t.pilot,t.replay,t.phases,t.largest,t.reductions,t.tests,t.moves,t.scanned);
        printf(" comparisons=%" PRIu64 " margin=%" PRId64 " reads=%" PRIu64 " writes=%" PRIu64
               " peak=%" PRIu64 " traffic_lower=%d",c.comparisons,c.margin,c.reads,c.writes,
               c.peak,c.reads+c.writes < full.reads+full.writes);
        if (bounded) {
            if (i == 1) base = c;
            SearchStats s = stats[i-1];
            report_search(s,t,c,base,work[0].skipped,g,f);
            if (control == 0) CHECK(s.first_cost > 27*(w-8)*(h-8) && s.rank > 1 && s.changes);
            if (control > 0) {
                CHECK(!g.reliable && g.costs.ties == 289 && t.complete == 289);
                CHECK(c.comparisons == t.pilot+full.comparisons && c.margin < 0);
                CHECK(s.opportunities == 287 && !s.cap_stops);
            }
        }
        Comparison comparison = {&run,mask,i,true};
        CHECK(!report_pair(p,case_number(index),&comparison) && !mismatch);
    }
}

/* Hold endpoints fixed while replacing the withheld midpoint, labels
 * and prior control result. Compare active predictions across runs. */
static void confidence_isolation(Pair *p, uint8_t *mask)
{
    Pair other;
    setup(&other,127,73,3);
    layered_fixture(p->image,mask,4,true);
    SparseRun run[2];
    ProgressWork work[2][2];
    SearchStats stats[2][2];
    for (int i = 0; i < 2; ++i) {
        Pair *q = i ? &other : p;
        if (i) {
            for (int t = FIRST; t <= LAST; t += 2)
                memcpy(q->image[t].data,p->image[t].data,p->image[t].layout.bytes);
            memset(mask,0,127*73);
            memset(q->image[TRUTH].data,255,q->image[TRUTH].layout.bytes);
            q->scratch.global = (GlobalEstimate){.reliable=true,.d={8,-8}};
            memset(&run[i],0x55,sizeof run[i]);
        }
        CHECK(!confidence_compare(&q->scratch,view(q->image[FIRST]),view(q->image[LAST]),
                                  q->image+FULL,&run[i],work[i],stats[i]));
    }
    for (int i = 0; i < 2; ++i) {
        LocalOutput a = p->image[FULL+1+i], b = other.image[FULL+1+i];
        CHECK(!memcmp(a.data,b.data,a.layout.bytes));
        CHECK(!memcmp(a.decisions,b.decisions,127*73));
        CHECK(!differs(run[0].motion[i+1],run[1].motion[i+1]));
        CHECK(work[0][i].phases == work[1][i].phases && work[0][i].tests == work[1][i].tests);
        CHECK(stats[0][i].rank == stats[1][i].rank &&
              stats[0][i].cap_stops == stats[1][i].cap_stops);
    }
    cleanup(&other);
}

static void paired_suite(int w, int h, bool progressive, bool bounded)
{
    static const char *states[] = {"inconclusive","accepted","ambiguous","cost"};
    static const char *paths[] = {"full","direct0","verified0","direct1","verified1"};
    Pair p;
    setup(&p,w,h,progressive ? 3 : PATHS);
    uint8_t *mask = malloc(w*h);
    CHECK(mask);
    score_controls();
    int worst[PATHS] = {0}, winner[PATHS] = {0};
    unsigned n = (w-8)*(h-8);
    for (int index = 1; index <= 40+FOCUSED_CASES; ++index) {
        int id = case_number(index);
        bool layered = index > 16 && index <= 40;
        if (index <= 16) fixture(&p,id);
        else if (layered) layered_fixture(p.image,mask,id,mirror(index));
        else sparse_fixture(p.image,id-1);
        if (progressive) {
            progressive_pair(&p,index,layered ? mask : NULL,bounded,-1);
            continue;
        }

        SparseRun run;
        LocalInput a = view(p.image[FIRST]), b = view(p.image[LAST]);
        CHECK(!sparse_compare(&p.scratch,a,b,p.image+FULL,&run));
        memcpy(p.global,run.motion,sizeof p.global);
        GlobalEstimate f = run.motion[0];
        printf("sparse %dx%d suite=%s case=%d flip=%d support=%u sparse=%u comparisons=%u",
               w,h,suite_name(index),id,mirror(index),n,run.support,289*n);
        sparse_row(f);
        printf(" second=%d ties=%d used=%u\n",f.costs.second,f.costs.ties,run.used[0]);
        if (index <= 16) {
            for (int m = FIXED_PHASE; m <= ROTATING_PHASE; ++m) {
                Screen screen;
                sparse_screen(a,b,m,&screen);
                printf("  mask=%s differs=%d",m ? "rotating" : "fixed",differs(f,screen.direct));
                sparse_row(screen.direct);
                printf(" ties=%d\n",screen.direct.costs.ties);
            }
        }
        for (int i = 1; i < PATHS; ++i) {
            GlobalEstimate g = run.motion[i];
            printf("  path=%s",paths[i]);
            sparse_row(g);
            uint64_t comparisons = 289*run.support;
            if (i == VERIFIED_0 || i == VERIFIED_1) {
                Certificate t = run.cert[(i-VERIFIED_0)/2];
                CHECK(t.rereads == (uint64_t)t.examined*n && t.examined <= FINALISTS);
                comparisons += t.rereads;
                CHECK(comparisons <= 3ULL*289*n/10);
                if (g.reliable) CHECK(same_motion(f,g) && f.costs.best == g.costs.best);
                printf(" status=%s examined=%d observed_ties=%d",
                       states[t.verdict],t.examined,g.costs.ties);
                if (t.examined > 1) printf(" observed_second=%d",g.costs.second);
                printf(" unseen=%d bound=%d rereads=%" PRIu64,t.unseen,t.bound,t.rereads);
            } else {
                printf(" differs=%d second=%d ties=%d",differs(f,g),g.costs.second,g.costs.ties);
            }
            printf(" comparisons=%" PRIu64,comparisons);
            Comparison c = {&run,layered ? mask : NULL,i,false};
            int delta = report_pair(&p,id,&c);
            if (!winner[i] || worse(delta,index,worst[i],winner[i])) {
                worst[i] = delta;
                winner[i] = index;
            }
        }
    }
    if (bounded && w == 127 && h == 73) {
        confidence_isolation(&p,mask);
        for (int id = 0; id < 3; ++id) {
            adversary(&p,id);
            progressive_pair(&p,1,NULL,true,id);
        }
    }
    for (int i = 1; !progressive && i < PATHS; ++i)
        printf("sparse %dx%d worst=%s suite=%s case=%d flip=%d delta=%+d\n",
               w,h,paths[i],suite_name(winner[i]),case_number(winner[i]),mirror(winner[i]),worst[i]);
    free(mask);
    cleanup(&p);
}

void sparse_suite(int w, int h) { paired_suite(w,h,false,false); }
void progressive_suite(int w, int h) { paired_suite(w,h,true,false); }
void confidence_suite(int w, int h) { paired_suite(w,h,true,true); }
