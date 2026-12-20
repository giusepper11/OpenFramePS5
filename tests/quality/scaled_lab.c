#include "shared.h"
#include "sparse.h"
#include "progressive.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "scaled check failed at line %d: %s\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); } } while (0)

enum { A, REF, B, OUTPUT, IMAGES = OUTPUT + METHODS, PAD = 13, GUARD = 0xa5 };
typedef struct {
    Scratch s;
    LocalOutput image[IMAGES];
    uint8_t *mask;
    Geometry scene;
} Lab;

static uint8_t *pixel(LocalOutput i, int x, int y)
{
    return i.data + y*i.layout.stride + 3*x;
}

static LocalInput input(LocalOutput i)
{
    return (LocalInput){i.data, i.layout, i.time_us};
}

static void setup(Lab *lab, int w, int h)
{
    CHECK(scratch_init(&lab->s, w, h));
    size_t n = w*h, stride = 3*w + PAD;
    lab->mask = malloc(n);
    CHECK(lab->mask);
    for (int i = 0; i < IMAGES; ++i) {
        uint8_t *data = malloc(stride*h+2), *map = malloc(n+2);
        CHECK(data && map);
        memset(data, GUARD, stride*h+2);
        memset(map, GUARD, n+2);
        lab->image[i] = (LocalOutput){data+1, {w, h, RGB8, stride, stride*h}, 100+i, map+1, n};
    }
}

static void cleanup(Lab *lab)
{
    for (int i = 0; i < IMAGES; ++i) {
        free(lab->image[i].data-1);
        free(lab->image[i].decisions-1);
    }
    free(lab->mask);
    scratch_free(&lab->s);
}

static void invalid(Lab *lab)
{
    Scratch *s = &lab->s;
    LocalOutput *out = lab->image+OUTPUT;
    LocalInput a = input(lab->image[A]), b = input(lab->image[B]);
    s->counts[0][0] = 42;
    for (int i = 0; i < 11; ++i) {
        LocalInput bad = b;
        LocalOutput saved = out[METHODS-1];
        switch (i) {
        case 0: ++bad.layout.width; break;
        case 1: bad.layout.height = 0; break;
        case 2: bad.layout.stride = 1; break;
        case 3: bad.layout.bytes -= PAD+1; break;
        case 4: bad.layout.stride = SIZE_MAX; break;
        case 5: bad.layout.bytes = SIZE_MAX; break;
        case 6: bad.time_us = a.time_us-1; break;
        case 7: bad.time_us = a.time_us; break;
        case 8: bad.time_us = a.time_us+1; break;
        case 9: --out[METHODS-1].decision_bytes; break;
        case 10: out[METHODS-1].layout.bytes = 0; break;
        }
        CHECK(scaled_compare(s, a, bad, out));
        CHECK(s->counts[0][0] == 42 && !s->blocks[0].support);
        for (int m = 0; m < METHODS; ++m) {
            CHECK(out[m].time_us == 100u+OUTPUT+m);
            for (size_t j = 0; j < saved.layout.bytes; ++j)
                CHECK(out[m].data[j] == GUARD);
            for (size_t j = 0; j < saved.decision_bytes; ++j)
                CHECK(out[m].decisions[j] == GUARD);
        }
        out[METHODS-1] = saved;
    }
}

static void predict_lab(Lab *lab)
{
    LocalOutput *im = lab->image;
    const char *error = scaled_compare(&lab->s, input(im[A]), input(im[B]), im+OUTPUT);
    if (error)
        fprintf(stderr, "%s\n", error);
    CHECK(!error);
    for (int i = 0; i < IMAGES; ++i) {
        Layout l = im[i].layout;
        CHECK(im[i].data[-1] == GUARD && im[i].data[l.bytes] == GUARD);
        CHECK(im[i].decisions[-1] == GUARD && im[i].decisions[l.width*l.height] == GUARD);
        for (int y = 0; y < l.height; ++y)
            for (int j = 0; j < PAD; ++j)
                CHECK(pixel(im[i], l.width, y)[j] == GUARD);
        if (i >= OUTPUT) {
            unsigned n = 0;
            for (int d = 0; d < DECISION_COUNT; ++d)
                n += lab->s.counts[i-OUTPUT][d];
            CHECK(n == (unsigned)(l.width*l.height) && im[i].time_us == im[REF].time_us);
        }
    }
}

static unsigned enumerate(int w, int h, int left, int top, Shift seed, int radius)
{
    unsigned count = 0;
    for (int y = top; y < top+BLOCK && y < h; ++y)
        for (int x = left; x < left+BLOCK && x < w; ++x) {
            bool valid = true;
            for (int j = -radius; j <= radius && valid; ++j)
                for (int i = -radius; i <= radius; ++i) {
                    int dx = seed.x+i, dy = seed.y+j;
                    /* Round the midpoint offset toward positive infinity. */
                    int ax = x - dx/2 + (dx < 0 && dx%2);
                    int ay = y - dy/2 + (dy < 0 && dy%2);
                    if (ax < 0 || ay < 0 || ax >= w || ay >= h ||
                        ax+dx < 0 || ay+dy < 0 || ax+dx >= w || ay+dy >= h)
                        valid = false;
                }
            count += valid;
        }
    return count;
}

static bool same(BlockEstimate a, BlockEstimate b)
{
    return a.d.x == b.d.x && a.d.y == b.d.y && a.confidence == b.confidence &&
           a.costs.best == b.costs.best && a.costs.second == b.costs.second &&
           a.costs.ties == b.costs.ties;
}

static void parity(Lab *lab, Image frames[3])
{
    MotionPrediction old[MQ_COUNT];
    ConfidenceReport report;
    for (int veto = 0; veto <= 1; ++veto) {
        CHECK(compare_confidence(frames, frames+2, (ConfidencePolicy){16, true, !veto}, old, &report));
        for (int m = 0; m < MQ_COUNT; ++m) {
            int index = m == CORRECTED && veto ? VETO_ONLY : m;
            LocalOutput result = lab->image[OUTPUT+index];
            CHECK(!memcmp(result.decisions, old[m].decisions, WIDTH*HEIGHT));
            CHECK(!memcmp(lab->s.counts[index], old[m].counts, sizeof old[m].counts));
            CHECK(lab->s.rescues[index] == old[m].global_rescues);
            for (int y = 0; y < HEIGHT; ++y)
                CHECK(!memcmp(pixel(result, 0, y), old[m].image.rgb[y], WIDTH*3));
        }
        for (int j = 0; j < BLOCKS_Y; ++j)
            for (int i = 0; i < BLOCKS_X; ++i) {
                ScaledBlock k = lab->s.blocks[j*BLOCKS_X+i];
                CHECK(same(k.coarse, old[0].blocks[j][i]) && same(k.refined, old[1].blocks[j][i]));
                CHECK(k.support == report.support[j][i]);
                CHECK(k.action[veto ? VETO_ONLY : CORRECTED] == report.actions[j][i]);
            }
    }
}

static void edges(Lab *lab)
{
    Scratch *s = &lab->s;
    int w = s->width, h = s->height;
    if (w == 127) {
        CHECK(s->half[0].layout.width == 64 && s->half[0].layout.height == 37);
        CHECK(s->cols*s->rows == 160 && ((s->cols+1)/2)*((s->rows+1)/2) == 40);
    }
    for (int y = 0; y < h; y += BLOCK)
        for (int x = 0; x < w; x += BLOCK) {
            ScaledBlock k = s->blocks[y/BLOCK*s->cols+x/BLOCK];
            CHECK(k.support == enumerate(w, h, x, y, k.coarse.d, 1));
            if (x%16 == 0 && y%16 == 0) {
                unsigned n;
                search_view(s->half[0], s->half[1], x/2, y/2, (Shift){0, 0}, 8, &n);
                CHECK(n == enumerate((w+1)/2, (h+1)/2, x/2, y/2, (Shift){0, 0}, 8));
            }
        }
    if (w == 127) {
        LocalInput a = input(lab->image[A]);
        CHECK(!memcmp(texel(s->half[0], 63, 36), texel(a, 126, 72), 3));
        CHECK(*texel(s->half[0], 63, 0) == (*texel(a, 126, 0)+*texel(a, 126, 1)+1)/2);
        CHECK(*texel(s->half[0], 0, 36) == (*texel(a, 0, 72)+*texel(a, 1, 72)+1)/2);
    }
}

static void texture(uint8_t *p, int u, int v, int t)
{
    p[0] = (uint8_t)((t ? 31 : 17)*u);
    p[1] = (uint8_t)((t ? 11 : 29)*v);
    int size = t ? 7 : 4;
    p[2] = (uint8_t)(7*u+13*v+96*((u/size+v/size)%2));
}

static int error_at(LocalOutput prediction, LocalOutput ref, int x, int y)
{
    int error = 0;
    for (int c = 0; c < 3; ++c)
        error += abs(pixel(prediction, x, y)[c]-pixel(ref, x, y)[c]);
    return error;
}

static void controls(Lab *lab)
{
    int w = lab->s.width, h = lab->s.height;
    LocalOutput *im = lab->image;
    for (int step = -2; step <= 2; step += 2) {
        for (int f = A; f <= B; ++f)
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    texture(pixel(im[f], x, y), 64+x-step*(f-1), 64+y, 0);
        predict_lab(lab);
        CHECK(lab->s.global.reliable && lab->s.global.d.x == step*2);
        if (w < 1280)
            edges(lab);
        for (int m = 0; m < METHODS; ++m)
            for (int y = 0; y < h; ++y)
                for (int x = abs(step); x < w-abs(step); ++x)
                    CHECK(!error_at(im[OUTPUT+m], im[REF], x, y));
        printf("%dx%d control dx=%+d exact_pixels=%d\n", w, h, step*2, (w-2*abs(step))*h);
    }

    for (int f = A; f <= B; ++f)
        for (int y = 0; y < h; ++y)
            memset(pixel(im[f], 0, y), f, 3*w);
    predict_lab(lab);
    CHECK(!lab->s.global.reliable);
    if (w == 127)
        CHECK(!lab->s.blocks[159].support);
    for (int m = 0; m < METHODS; ++m) {
        CHECK(lab->s.counts[m][FALLBACK] == (unsigned)(w*h));
        uint64_t sae = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                CHECK(!error_at(im[OUTPUT+m], im[A], x, y));
                sae += error_at(im[OUTPUT+m], im[REF], x, y);
            }
        CHECK(sae == (unsigned)(3*w*h));
    }
    memset(lab->mask, 255, w*h);
    *im[REF].data = 99;
    predict_lab(lab);
    for (int m = 0; m < METHODS; ++m) {
        CHECK(lab->s.counts[m][FALLBACK] == (unsigned)(w*h));
        for (int y = 0; y < h; ++y)
            CHECK(!memcmp(pixel(im[OUTPUT+m], 0, y), pixel(im[A], 0, y), 3*w));
    }
}

enum { FULL, FG, BG, OVERLAY, RING, A_STRIP, B_STRIP, REGIONS };
const char *const scaled_regions[LAYER_COUNT] = {"full", "foreground", "background", "hud", "ring", "A-only", "B-only"};
static const char *methods[] = {"half", "original", "corrected", "veto"};
static const char *orientation[] = {"native", "mirror"};

enum { MIXED = FG | BG };

/* Only the withheld midpoint mask determines output composition. */
static int composition(const uint8_t *mask, int w, int h, int x, int y)
{
    int layers = 0;
    for (int j = y; j < y+BLOCK && j < h; ++j)
        for (int i = x; i < x+BLOCK && i < w; ++i) {
            int r = mask[j*w+i];
            CHECK(r == FG || r == BG);
            layers |= r;
        }
    return layers;
}

static void check_composition(void)
{
    uint8_t mask[9*9+PAD];
    for (int flip = 0; flip < 2; ++flip) {
        memset(mask, GUARD, sizeof mask);
        for (int y = 0; y < 9; ++y)
            for (int x = 0; x < 9; ++x)
                mask[y*9+x] = (flip ? 8-x : x) < 8 ? FG : BG;
        CHECK(composition(mask, 9, 9, 0, 0) == (flip ? MIXED : FG));
        CHECK(composition(mask, 9, 9, 0, 8) == (flip ? MIXED : FG));
        CHECK(composition(mask, 9, 9, 8, 0) == (flip ? FG : BG));
        CHECK(composition(mask, 9, 9, 8, 8) == (flip ? FG : BG));
    }
}

typedef struct {
    int64_t sae[METHODS], samples;
} Layer;

typedef struct {
    int64_t first, second, gain, loss;
    unsigned better, equal, worse;
} Effect;

static void record_effect(Effect *e, int first, int second)
{
    e->first += first;
    e->second += second;
    if (first < second) {
        e->gain += first-second;
        ++e->better;
    } else if (first > second) {
        e->loss += first-second;
        ++e->worse;
    } else {
        ++e->equal;
    }
}

static unsigned pixels(Effect e)
{
    return e.better+e.equal+e.worse;
}

static void check_effect(void)
{
    Effect e = {0};
    CHECK(!pixels(e) && !e.gain && !e.loss);
    record_effect(&e, 2, 7);
    record_effect(&e, 8, 3);
    record_effect(&e, 4, 4);
    CHECK(e.first == 14 && e.second == 14 && e.gain == -5 && e.loss == 5);
    CHECK(e.better == 1 && e.equal == 1 && e.worse == 1);
}

enum Route { STILL_ROUTE, LOCAL_ROUTE, GLOBAL_ROUTE, FALLBACK_ROUTE, ROUTES };

static enum Route route(ScaledBlock k, int method, Decision d)
{
    if (d == STATIONARY) return STILL_ROUTE;
    if (d == FALLBACK) return FALLBACK_ROUTE;
    if (k.action[method] == MQ_INHERITED ||
        (k.action[method] != MQ_REJECTED && k.refined.confidence == STRONG))
        return LOCAL_ROUTE;
    return GLOBAL_ROUTE;
}

static void trace_block(Lab *lab, int target, int flip, int x, int y)
{
    static const char *routes[] = {"stationary", "local", "global", "fallback"};
    Effect transitions[BG+1][ROUTES][ROUTES] = {0};
    Scratch *s = &lab->s;
    ScaledBlock k = s->blocks[y/BLOCK*s->cols+x/BLOCK];
    LocalOutput *out = lab->image+OUTPUT;
    for (int j = y; j < y+BLOCK && j < s->height; ++j)
        for (int i = x; i < x+BLOCK && i < s->width; ++i) {
            int p = j*s->width+i;
            int from = route(k, VETO_ONLY, out[VETO_ONLY].decisions[p]);
            int to = route(k, CORRECTED, out[CORRECTED].decisions[p]);
            record_effect(&transitions[lab->mask[p]][from][to],
                          error_at(out[CORRECTED], lab->image[REF], i, j),
                          error_at(out[VETO_ONLY], lab->image[REF], i, j));
        }
    for (int r = FG; r <= BG; ++r)
        for (int a = 0; a < ROUTES; ++a)
            for (int b = 0; b < ROUTES; ++b) {
                Effect e = transitions[r][a][b];
                if (pixels(e))
                    printf("diag %dx%d %s target=%d block=%d,%d support=%u seed=%d,%d"
                           " refined=%d,%d global=%d,%d action=%s layer=%s %s->%s"
                           " pixels=%u delta=%+" PRId64 "\n",
                           s->width, s->height, orientation[flip], target, x, y, k.support,
                           k.coarse.d.x, k.coarse.d.y, k.refined.d.x, k.refined.d.y,
                           s->global.d.x, s->global.d.y,
                           k.action[CORRECTED] == MQ_INHERITED ? "inherit" :
                           k.action[CORRECTED] == MQ_REJECTED ? "reject" : "unchanged",
                           scaled_regions[r], routes[a], routes[b], pixels(e), e.first-e.second);
            }
}

static const char *classes[] = {"", "foreground", "background", "mixed"};
static const char *kinds[] = {"empty", "tie", "agree", "differ"};
static const char *changes[] = {"same", "confidence", "seed"};
static const char *strength[] = {"strong", "weak", "ambiguous"};

typedef struct {
    Effect score;
    int64_t original;
    unsigned routes[2][ROUTES];
} Pair;

static void print_pair(const Pair *p)
{
    Effect e = p->score;
    CHECK(e.gain+e.loss == e.first-e.second);
    printf(" pixels=%u shared=%" PRId64 " replay=%" PRId64 " delta=%+" PRId64
           " gain=%u/%+" PRId64 " loss=%u/%+" PRId64 " equal=%u shared_vs_original=%+" PRId64,
           pixels(e), e.second, e.first, e.first-e.second, e.better, e.gain,
           e.worse, e.loss, e.equal, e.second-p->original);
    for (int m = 0; m < 2; ++m) {
        const unsigned *r = p->routes[m];
        CHECK(r[0]+r[1]+r[2]+r[3] == pixels(e));
        printf(" %s_routes=%u/%u/%u/%u", m ? "replay" : "shared", r[0],r[1],r[2],r[3]);
    }
    puts("");
}

static void print_path(const char *name, ScaledBlock k, unsigned support)
{
    BlockEstimate c = k.coarse, r = k.refined;
    printf(" %s_seed=%d,%d/%u/%s/ties%d refined=%d,%d/%u/%s/ties%d action=%s",
           name, c.d.x,c.d.y,support,strength[c.confidence],c.costs.ties,
           r.d.x,r.d.y,k.support,strength[r.confidence],r.costs.ties,
           k.action[CORRECTED] == MQ_INHERITED ? "inherit" :
           k.action[CORRECTED] == MQ_REJECTED ? "reject" : "unchanged");
}

static void trace_shared(Geometry scene, int target, int x, int y, int kind, const Group *g,
                         int q, ScaledBlock shared, ScaledBlock own, GlobalEstimate global,
                         const Pair layers[BG+1])
{
    const Evidence *e = &g->part[q];
    Coverage a = footprints(scene,x,y,g->shared.estimate.d,0);
    Coverage b = footprints(scene,x,y,g->shared.estimate.d,1);
    CHECK(a.fg+a.bg+a.mixed == e->support && b.fg+b.bg+b.mixed == e->support);
    printf("shared %dx%d %s target=%d group=%d,%d block=%d,%d class=%s evidence=%s change=%s",
           scene.width,scene.height,orientation[scene.flip],target,x/16*16,y/16*16,x,y,
           classes[kind],kinds[evidence_kind(g,q)],changes[seed_change(shared.coarse,own.coarse)]);
    int d[4];
    if (contributions(g,g->shared.runner,d)) {
        MotionCosts costs = g->shared.estimate.costs;
        CHECK(d[0]+d[1]+d[2]+d[3] == costs.second-costs.best);
        printf(" margin=%d part=%+d",costs.second-costs.best,d[q]);
    } else printf(" margin=NA part=NA");
    if (evidence_kind(g,q) == DIFFERS) {
        CHECK(contributions(g,e->winner,d));
        printf(" competitor=%+d,%+d,%+d,%+d",d[0],d[1],d[2],d[3]);
    }
    printf(" A=%u/%u/%u B=%u/%u/%u global=%d,%d/%d",a.fg,a.bg,a.mixed,b.fg,b.bg,b.mixed,
           global.d.x,global.d.y,global.reliable);
    print_path("shared",shared,g->shared.support);
    print_path("replay",own,e->support);
    puts("");
    for (int r = FG; r <= BG; ++r)
        if (pixels(layers[r].score)) {
            printf("shared %dx%d %s target=%d block=%d,%d layer=%s",scene.width,scene.height,
                   orientation[scene.flip],target,x,y,scaled_regions[r]);
            print_pair(&layers[r]);
        }
}

static void add_pixel(Pair *p, int shared, int replay, int original, int from, int to)
{
    record_effect(&p->score,replay,shared);
    p->original += original;
    ++p->routes[0][from];
    ++p->routes[1][to];
}

/* Negative trace coordinates select the complete paired run. */
static void shared_report(Lab *lab, Geometry scene, int target, const Layer *totals,
                          int tx, int ty)
{
    Scratch *s = &lab->s;
    int w = s->width, h = s->height;
    bool trace = tx >= 0;
    LocalOutput *im = lab->image, shared = im[OUTPUT+CORRECTED];
    LocalOutput out = {malloc(3*w*h),{w,h,RGB8,3*w,3*w*h},shared.time_us,malloc(w*h),w*h};
    CHECK(out.data && out.decisions);
    unsigned counts[DECISION_COUNT] = {0}, rescues = 0;
    Pair bins[MIXED+1][KINDS][2][BG+1] = {0};
    for (int gy = trace ? ty/16*16 : 0; gy < h; gy += 16) {
        if (trace && gy > ty) break;
        for (int gx = trace ? tx/16*16 : 0; gx < w; gx += 16) {
            if (trace && gx > tx) break;
            Group g;
            partition(&g,s->half[0],s->half[1],gx/2,gy/2);
            BlockEstimate check = g.shared.estimate;
            check.d.x *= 2;
            check.d.y *= 2;
            for (int q = 0; q < 4; ++q) {
                int x = gx+8*(q%2), y = gy+8*(q/2);
                if (x >= w || y >= h) continue;
                ScaledBlock k = s->blocks[y/BLOCK*s->cols+x/BLOCK];
                CHECK(same(check,k.coarse));
                ScaledBlock own = replay_block(input(im[A]),input(im[B]),x,y,s->global,
                                               g.part[q].estimate,out,counts,&rescues);
                int kind = composition(lab->mask,w,h,x,y);
                int evidence = evidence_kind(&g,q);
                Pair layers[BG+1] = {0};
                Pair *bin = bins[kind][evidence][g.shared.estimate.costs.ties > 1];
                for (int j = y; j < y+8 && j < h; ++j)
                    for (int i = x; i < x+8 && i < w; ++i) {
                        int p = j*w+i, r = lab->mask[p];
                        int a = error_at(shared,im[REF],i,j), b = error_at(out,im[REF],i,j);
                        int orig = error_at(im[OUTPUT+ORIGINAL],im[REF],i,j);
                        int from = route(k,CORRECTED,shared.decisions[p]);
                        int to = route(own,CORRECTED,out.decisions[p]);
                        add_pixel(&bin[r],a,b,orig,from,to);
                        add_pixel(&layers[r],a,b,orig,from,to);
                    }
                if (trace || (w == WIDTH && k.action[CORRECTED] == MQ_INHERITED))
                    trace_shared(scene,target,x,y,kind,&g,q,k,own,s->global,layers);
            }
        }
    }
    if (!trace) {
        Effect direct[BG+1] = {0};
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int a = error_at(shared,im[REF],x,y), b = error_at(out,im[REF],x,y);
                record_effect(&direct[lab->mask[y*w+x]],b,a);
                record_effect(&direct[FULL],b,a);
            }
        unsigned routes[2][ROUTES] = {0};
        for (int r = FG; r <= BG; ++r) {
            Effect sum = {0};
            int64_t orig = 0;
            for (int c = FG; c <= MIXED; ++c)
                for (int k = 0; k < KINDS; ++k)
                    for (int t = 0; t <= 1; ++t) {
                        Pair *p = &bins[c][k][t][r];
                        Effect e = p->score;
                        if (!pixels(e)) continue;
                        printf("shared %dx%d %s target=%d class=%s evidence=%s shared_tie=%d layer=%s",
                               w,h,orientation[scene.flip],target,classes[c],kinds[k],t,scaled_regions[r]);
                        print_pair(p);
                        sum.first += e.first;
                        sum.second += e.second;
                        sum.gain += e.gain;
                        sum.loss += e.loss;
                        sum.better += e.better;
                        sum.worse += e.worse;
                        sum.equal += e.equal;
                        orig += p->original;
                        for (int m = 0; m < 2; ++m)
                            for (int d = 0; d < ROUTES; ++d)
                                routes[m][d] += p->routes[m][d];
                    }
            Effect e = direct[r];
            CHECK(sum.first == e.first && sum.second == e.second && sum.gain == e.gain &&
                  sum.loss == e.loss && sum.better == e.better && sum.equal == e.equal &&
                  sum.worse == e.worse && orig == totals[r].sae[ORIGINAL]);
        }
        for (int r = FULL; r <= BG; ++r) {
            Effect e = direct[r];
            CHECK(e.second == totals[r].sae[CORRECTED] && 3*pixels(e) == totals[r].samples);
            printf("shared %dx%d %s target=%d total=%s pixels=%u shared=%" PRId64
                   " replay=%" PRId64 " delta=%+" PRId64 "\n",w,h,orientation[scene.flip],
                   target,scaled_regions[r],pixels(e),e.second,e.first,e.first-e.second);
        }
        CHECK(direct[FULL].first == direct[FG].first+direct[BG].first);
        for (int m = 0; m < 2; ++m) {
            unsigned *n = m ? counts : s->counts[CORRECTED];
            CHECK(routes[m][STILL_ROUTE] == n[STATIONARY] && routes[m][FALLBACK_ROUTE] == n[FALLBACK]);
            CHECK(routes[m][GLOBAL_ROUTE] == (m ? rescues : s->rescues[CORRECTED]));
            CHECK(routes[m][LOCAL_ROUTE]+routes[m][GLOBAL_ROUTE] == n[MATCHED]+n[A_ONLY]+n[B_ONLY]);
        }
    }
    free(out.data);
    free(out.decisions);
}

static bool compare_policies;
static const char *policy_names[] = {"half","original","corrected","veto","A","B","C"};

typedef struct {
    uint8_t rgb[64][CHANNELS];
    Decision decision[64];
    enum Route path[64];
    unsigned rescues;
    ConfidenceAction action;
} Prediction;

static Prediction predict_policy(LocalInput a, LocalInput b, GlobalEstimate global,
                                 const ScaledBlock *k, const Group *g, int q, int m,
                                 int x, int y)
{
    Prediction p = {0};
    BlockEstimate motion = policy_motion(k,g,q,m,&p.action);
    for (int j = y; j < y+BLOCK && j < a.layout.height; ++j)
        for (int i = x; i < x+BLOCK && i < a.layout.width; ++i) {
            int n = (j-y)*BLOCK+i-x;
            Decision d = reconstruct_view(a,b,i,j,global,motion,p.rgb[n],&p.rescues);
            p.decision[n] = d;
            p.path[n] = d == STATIONARY ? STILL_ROUTE : d == FALLBACK ? FALLBACK_ROUTE :
                        motion.confidence == STRONG ? LOCAL_ROUTE : GLOBAL_ROUTE;
        }
    return p;
}

typedef struct {
    Effect paired[METHODS+1];
    unsigned routes[ROUTES];
} PolicyScore;

static void policy_report(Lab *lab, int target, int flip, const Layer *totals, int tx, int ty)
{
    Scratch *s = &lab->s;
    int w = s->width, h = s->height;
    LocalOutput *im = lab->image;
    LocalInput a = input(im[A]), b = input(im[B]);
    enum { RUNS = 2*POLICIES };
    unsigned support[] = {(w-8)*(h-8), 0};
    GlobalEstimate globals[] = {s->global, reduced_global(s->half[0],s->half[1],&support[1])};
    PolicyScore scores[RUNS][REGIONS] = {0};
    int64_t direct[RUNS] = {0};
    unsigned rescues[RUNS] = {0}, stopped[RUNS][2] = {0};
    bool crop = tx >= 0;
    for (int gy = crop ? ty/16*16 : 0; gy < h && (!crop || gy <= ty); gy += 16)
        for (int gx = crop ? tx/16*16 : 0; gx < w && (!crop || gx <= tx); gx += 16) {
            Group g;
            partition(&g,s->half[0],s->half[1],gx/2,gy/2);
            for (int q = 0; q < 4; ++q) {
                int x = gx+8*(q%2), y = gy+8*(q/2);
                if (x >= w || y >= h || (crop && (x != tx || y != ty))) continue;
                const ScaledBlock *k = &s->blocks[y/BLOCK*s->cols+x/BLOCK];
                Prediction p[RUNS];
                for (int m = 0; m < RUNS; ++m) {
                    int method = m%POLICIES;
                    p[m] = predict_policy(a,b,globals[m/POLICIES],k,&g,q,method,x,y);
                    CHECK(p[m].action == p[method].action);
                    rescues[m] += p[m].rescues;
                    if (method >= POLICY_A && p[CORRECTED].action == MQ_INHERITED &&
                        p[m].action != MQ_INHERITED)
                        ++stopped[m][g.part[q].support != 0];
                }
                for (int j = y; j < y+8 && j < h; ++j)
                    for (int i = x; i < x+8 && i < w; ++i) {
                        int n = (j-y)*8+i-x, pos = j*w+i, errors[RUNS] = {0};
                        for (int m = 0; m < RUNS; ++m) {
                            if (m < METHODS) {
                                CHECK(!memcmp(p[m].rgb[n],pixel(im[OUTPUT+m],i,j),3));
                                CHECK(p[m].decision[n] == im[OUTPUT+m].decisions[pos]);
                            }
                            if (m >= POLICIES) {
                                Prediction *full = &p[m-POLICIES];
                                if (full->path[n] == LOCAL_ROUTE || full->path[n] == STILL_ROUTE) {
                                    CHECK(p[m].decision[n] == full->decision[n]);
                                    CHECK(!memcmp(p[m].rgb[n],full->rgb[n],3));
                                }
                            }
                            for (int c = 0; c < 3; ++c)
                                errors[m] += abs(p[m].rgb[n][c]-pixel(im[REF],i,j)[c]);
                        }
                        for (int m = 0; m < RUNS; ++m)
                            direct[m] += errors[m];
                        for (int m = 0; m < RUNS; ++m)
                            for (int r = lab->mask[pos]; ; r = FULL) {
                                PolicyScore *z = &scores[m][r];
                                ++z->routes[p[m].path[n]];
                                for (int t = 0; t < METHODS; ++t)
                                    record_effect(&z->paired[t],errors[m],errors[m/POLICIES*POLICIES+t]);
                                record_effect(&z->paired[METHODS],errors[m],errors[m%POLICIES]);
                                if (r == FULL) break;
                            }
                    }
            }
        }
    for (int m = 0; m < RUNS; ++m) {
        int scale = m/POLICIES;
        GlobalEstimate g = globals[scale];
        CHECK(scores[m][FULL].paired[0].first == direct[m]);
        CHECK(scores[m][FULL].routes[GLOBAL_ROUTE] == rescues[m]);
        if (scores[m][FG].paired[0].first || scores[m][BG].paired[0].first)
            CHECK(scores[m][FG].paired[0].first+scores[m][BG].paired[0].first ==
                  scores[m][FULL].paired[0].first);
        for (int r = FULL; r < REGIONS; ++r) {
            PolicyScore *z = &scores[m][r];
            unsigned *v = z->routes, count = v[0]+v[1]+v[2]+v[3];
            if (!crop) CHECK(3*count == totals[r].samples);
            if (!count) continue;
            printf("policy %dx%d %s target=%d scope=%s method=%s layer=%s sae=%" PRId64
                   " routes=%u/%u/%u/%u",w,h,orientation[flip],target,crop?"block":"frame",
                   policy_names[m%POLICIES],scaled_regions[r],z->paired[0].first,v[0],v[1],v[2],v[3]);
            printf(" scale=%s global=%d,%d exposure=%d reliable=%d support=%u ties=%d",
                   scale?"reduced":"full",g.d.x,g.d.y,g.exposure,g.reliable,support[scale],g.costs.ties);
            if (crop) printf(" block=%d,%d",tx,ty);
            if (r == FULL) printf(" stopped=%u/%u",stopped[m][0],stopped[m][1]);
            for (int t = 0; t <= METHODS; ++t) {
                Effect e = z->paired[t];
                CHECK(pixels(e) == count && e.first-e.second == e.gain+e.loss);
                if (t == METHODS)
                    CHECK(e.second == scores[m%POLICIES][r].paired[0].first);
                else if (!crop && !scale)
                    CHECK(e.second == totals[r].sae[t]);
                printf(" vs_%s=%+" PRId64 "/%u/%+" PRId64 "/%u/%+" PRId64 "/%u",
                       t == METHODS ? "full" : methods[t],e.first-e.second,e.better,e.gain,e.worse,e.loss,e.equal);
            }
            puts("");
        }
    }
}

static bool shared_motion;

static void diagnose(Lab *lab, int target, int flip, const Layer *totals)
{
    Effect groups[MIXED+1][2][BG+1] = {0};
    unsigned counts[METHODS][ROUTES] = {0};
    int w = lab->s.width, h = lab->s.height;
    LocalOutput *out = lab->image+OUTPUT;
    for (int y = 0; y < h; y += BLOCK)
        for (int x = 0; x < w; x += BLOCK) {
            int kind = composition(lab->mask, w, h, x, y);
            ScaledBlock k = lab->s.blocks[y/BLOCK*lab->s.cols+x/BLOCK];
            bool inherited = k.action[CORRECTED] == MQ_INHERITED;
            for (int j = y; j < y+BLOCK && j < h; ++j)
                for (int i = x; i < x+BLOCK && i < w; ++i) {
                    int r = lab->mask[j*w+i];
                    int c = error_at(out[CORRECTED], lab->image[REF], i, j);
                    int v = error_at(out[VETO_ONLY], lab->image[REF], i, j);
                    record_effect(&groups[kind][inherited][r], c, v);
                    for (int m = CORRECTED; m <= VETO_ONLY; ++m)
                        ++counts[m][route(k, m, out[m].decisions[j*w+i])];
                }
        }

    Layer frame = {0};
    for (int r = FG; r <= BG; ++r) {
        Layer layer = {0};
        for (int kind = FG; kind <= MIXED; ++kind)
            for (int a = 0; a <= 1; ++a) {
                Effect e = groups[kind][a][r];
                CHECK(e.gain+e.loss == e.first-e.second);
                layer.samples += 3*pixels(e);
                layer.sae[CORRECTED] += e.first;
                layer.sae[VETO_ONLY] += e.second;
                if (kind & r)
                    printf("diag %dx%d %s target=%d class=%s inherited=%d layer=%s pixels=%u"
                           " corrected=%" PRId64 " veto=%" PRId64 " delta=%+" PRId64
                           " gain=%u/%+" PRId64 " loss=%u/%+" PRId64 " equal=%u\n",
                           w, h, orientation[flip], target, classes[kind], a, scaled_regions[r], pixels(e),
                           e.first, e.second, e.first-e.second, e.better, e.gain,
                           e.worse, e.loss, e.equal);
            }
        CHECK(layer.samples == totals[r].samples);
        frame.samples += layer.samples;
        for (int m = CORRECTED; m <= VETO_ONLY; ++m) {
            CHECK(layer.sae[m] == totals[r].sae[m]);
            frame.sae[m] += layer.sae[m];
        }
    }
    CHECK(frame.samples == totals[FULL].samples);
    for (int m = CORRECTED; m <= VETO_ONLY; ++m) {
        CHECK(frame.sae[m] == totals[FULL].sae[m]);
        CHECK(counts[m][STILL_ROUTE] == lab->s.counts[m][STATIONARY]);
        CHECK(counts[m][FALLBACK_ROUTE] == lab->s.counts[m][FALLBACK]);
        CHECK(counts[m][GLOBAL_ROUTE] == lab->s.rescues[m]);
        CHECK(counts[m][LOCAL_ROUTE]+counts[m][GLOBAL_ROUTE] ==
              lab->s.counts[m][MATCHED]+lab->s.counts[m][A_ONLY]+lab->s.counts[m][B_ONLY]);
    }
}

static void legacy(bool report)
{
    Lab lab;
    setup(&lab, WIDTH, HEIGHT);
    for (int flip = 0; flip <= 1; ++flip) {
        Image frames[3];
        for (int f = A; f <= B; ++f) {
            Image src;
            render(PARALLAX, 4+f, &src);
            frames[f] = src;
            lab.image[f].time_us = src.time_us;
            for (int y = 0; y < HEIGHT; ++y)
                for (int x = 0; x < WIDTH; ++x) {
                    int u = flip ? WIDTH-1-x : x;
                    memcpy(frames[f].rgb[y][x], src.rgb[y][u], 3);
                    memcpy(pixel(lab.image[f], x, y), src.rgb[y][u], 3);
                    lab.mask[y*WIDTH+x] = u >= 19 && u <= 56 && y >= 8 && y <= 39 ? FG : BG;
                }
        }
        predict_lab(&lab);
        parity(&lab, frames);
        int inherited = 0;
        for (int i = 0; i < BLOCKS_X*BLOCKS_Y; ++i) {
            ScaledBlock k = lab.s.blocks[i];
            if (k.action[CORRECTED] != MQ_INHERITED)
                continue;
            int x = i%8*8, y = i/8*8;
            ++inherited;
            CHECK(x == (flip ? 48 : 56) && y >= 8 && y <= 32);
            CHECK(k.refined.d.x == (flip ? 2 : 6) && !k.refined.d.y);
            CHECK(k.support == (flip ? 64u : 32u));
            if (report)
                trace_block(&lab, 5, flip, x, y);
            printf("64x48 %s target=5 inherited x=%d y=%d dx=%+d dy=0 support=%u\n",
                   orientation[flip], x, y, k.refined.d.x, k.support);
        }
        CHECK(inherited == 4);
        int errors[METHODS][3] = {{0}};
        for (int m = 0; m < METHODS; ++m) {
            for (int y = 0; y < HEIGHT; ++y)
                for (int x = 0; x < WIDTH; ++x) {
                    int e = error_at(lab.image[OUTPUT+m], lab.image[REF], x, y);
                    errors[m][FULL] += e;
                    errors[m][lab.mask[y*WIDTH+x]] += e;
                }
            CHECK(errors[m][FULL] == errors[m][FG]+errors[m][BG]);
            printf("64x48 %s target=5 %s background=%d foreground=%d full=%d\n",
                   orientation[flip], methods[m], errors[m][BG], errors[m][FG], errors[m][FULL]);
        }
        CHECK(errors[ORIGINAL][BG] == 110980 && errors[ORIGINAL][FG] == 33402);
        CHECK(errors[CORRECTED][BG] == (flip ? 99834 : 126706));
        CHECK(errors[CORRECTED][FG] == (flip ? 33402 : 25982));
        CHECK(errors[CORRECTED][FULL]-errors[ORIGINAL][FULL] == (flip ? -11146 : 8306));
        if (report || shared_motion || compare_policies) {
            Layer totals[REGIONS] = {0};
            for (int p = 0; p < WIDTH*HEIGHT; ++p) {
                totals[lab.mask[p]].samples += 3;
                totals[FULL].samples += 3;
            }
            for (int r = FULL; r <= BG; ++r)
                for (int m = 0; m < METHODS; ++m)
                    totals[r].sae[m] = errors[m][r];
            if (shared_motion)
                shared_report(&lab,(Geometry){WIDTH,HEIGHT,19,57,8,40,flip},5,totals,-1,-1);
            if (compare_policies) policy_report(&lab,5,flip,totals,-1,-1);
            if (!report) continue;
            diagnose(&lab, 5, flip, totals);
            printf("diag 64x48 %s target=5 inherited=%d vs_original=%+d vs_veto=%+d\n",
                   orientation[flip], inherited, errors[CORRECTED][FULL]-errors[ORIGINAL][FULL],
                   errors[CORRECTED][FULL]-errors[VETO_ONLY][FULL]);
        }
    }
    cleanup(&lab);
}

static const int phases[] = {0, 1, 4, 7};

/* Targets 1..4 parallax, 5 HUD, 6 occlusion, then repeat with texture 1. */
static void fixture(Lab *lab, int target, int flip)
{
    int w = lab->s.width, h = lab->s.height;
    int scene = (target-1)%6, t = (target-1)/6;
    int right = scene < 4 ? (w/8-1)*8+phases[scene] : w/2+8;
    int left = right-(scene < 4 ? w/2 : 16);
    int top = scene < 4 ? h/6 : h/2-8, bottom = h-top;
    if (scene == 5)
        bottom = top+16;
    int count[REGIONS] = {0};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int col = flip ? w-1-x : x;
            int hx = x-w/2+32, hy = y-h/2+24;
            bool band = y >= top && y < bottom;
            int region = FULL;
            if (scene < 4)
                region = band && x >= left && x < right ? FG : BG;
            else if (scene == 4)
                region = hud_pixel(hx, hy) ? OVERLAY : ring_pixel(hx, hy) ? RING : FULL;
            else if (band && x >= right && x < right+4)
                region = A_STRIP;
            else if (band && x >= left-4 && x < left)
                region = B_STRIP;
            lab->mask[y*w+col] = region;
            ++count[region];
            for (int f = A; f <= B; ++f) {
                int dt = f-REF;
                int u = x-left-(scene < 4 ? 3 : 2)*dt;
                uint8_t *p = pixel(lab->image[f], col, y);
                int scroll = scene < 4 ? 1 : scene == 4 ? -2 : 2;
                texture(p, x+64+scroll*dt, y+64, t);
                if (scene == 4) {
                    if (hud_pixel(hx, hy))
                        memset(p, 255, 3);
                } else if (band && u >= 0 && u < right-left) {
                    p[0] = (uint8_t)(24+4*(y-top));
                    p[1] = (uint8_t)(96+3*u);
                    p[2] = 240;
                }
            }
        }
    if (scene < 4) {
        lab->scene = (Geometry){w,h,left,right,top,bottom,flip};
        CHECK(count[FG] == (bottom-top)*(right-left) && count[FG]+count[BG] == w*h);
        CHECK(lab->mask[top*w+(flip ? w-right : right-1)] == FG);
        CHECK(lab->mask[top*w+(flip ? w-1-right : right)] == BG);
    } else if (scene == 4) {
        CHECK(count[OVERLAY] == 44 && count[RING] == 112);
    } else {
        CHECK(count[A_STRIP] == 64 && count[B_STRIP] == 64);
        CHECK(lab->mask[top*w+(flip ? w-1-right : right)] == A_STRIP);
    }
}

typedef struct {
    int target, x, y;
    int64_t delta;
} Worst;

static bool worse(Worst a, Worst b)
{
    if (!b.target || a.delta != b.delta)
        return !b.target || a.delta > b.delta;
    if (a.target != b.target)
        return a.target < b.target;
    return a.y != b.y ? a.y < b.y : a.x < b.x;
}

static bool review(int region, Layer l)
{
    return (region == BG && l.sae[CORRECTED] > l.sae[ORIGINAL]) ||
           (region >= OVERLAY && l.sae[CORRECTED] > l.sae[HALF_SEARCH]);
}

void layered_fixture(LocalOutput frames[3], uint8_t *mask, int target, int flip)
{
    Lab lab = {.s.width=frames[0].layout.width,.s.height=frames[0].layout.height,.mask=mask};
    memcpy(lab.image,frames,3*sizeof *frames);
    fixture(&lab,target,flip);
}

static void check_loss(void)
{
    Layer bg = {{20, 10, 11, 10}, 3}, pooled = {{40, 30, 21, 30}, 6};
    CHECK(review(BG, bg) && !review(FULL, pooled) && pooled.sae[CORRECTED] < pooled.sae[ORIGINAL]);
    Worst b = {2, 8, 8, 1};
    CHECK(worse((Worst){1, 16, 16, 1}, b) && worse((Worst){2, 16, 0, 1}, b));
    CHECK(worse((Worst){2, 0, 8, 1}, b) && !worse(b, b));
}

/* Re-score the nine candidates directly on the intersection of their
 * endpoint addresses. Independent of the rectangular clipping helper. */
static void verify_block(Lab *lab, int x, int y, ScaledBlock k)
{
    int costs[9] = {0}, w = lab->s.width, h = lab->s.height;
    Shift seed = k.coarse.d;
    CHECK(k.support == enumerate(w, h, x, y, seed, 1));
    for (int j = y; j < y+BLOCK && j < h; ++j)
        for (int i = x; i < x+BLOCK && i < w; ++i) {
            int ax = i-seed.x/2, ay = j-seed.y/2;
            int bx = i+seed.x/2, by = j+seed.y/2;
            if (ax < 0 || bx < 0 || ay < 0 || by < 0 ||
                ax+1 >= w || bx+1 >= w || ay+1 >= h || by+1 >= h)
                continue;
            for (int n = 0; n < 9; ++n) {
                uint8_t *a = pixel(lab->image[A], ax+(n%3 == 0), ay+(n/3 == 0));
                uint8_t *b = pixel(lab->image[B], bx+(n%3 == 2), by+(n/3 == 2));
                for (int c = 0; c < 3; ++c)
                    costs[n] += abs(a[c]-b[c]);
            }
        }
    if (!k.support) {
        CHECK(!k.refined.costs.ties && k.refined.confidence == AMBIGUOUS);
        return;
    }
    int winner = 0;
    for (int n = 1; n < 9; ++n)
        if (costs[n] < costs[winner])
            winner = n;
    int second = winner ? costs[0] : costs[1];
    for (int n = 0; n < 9; ++n)
        if (n != winner && costs[n] < second)
            second = costs[n];
    CHECK(k.refined.costs.best == costs[winner] && k.refined.costs.second == second);
    CHECK(k.refined.d.x == seed.x+winner%3-1 && k.refined.d.y == seed.y+winner/3-1);
    bool veto = k.support < 16 && k.coarse.confidence != STRONG && k.refined.confidence == STRONG;
    bool inherit = k.support >= 16 && k.coarse.confidence == STRONG &&
                   k.refined.confidence == WEAK && winner == 4 && second > costs[winner];
    CHECK(k.action[VETO_ONLY] == (veto ? MQ_REJECTED : MQ_UNCHANGED));
    CHECK(k.action[CORRECTED] == (inherit ? MQ_INHERITED : k.action[VETO_ONLY]));
}

static void score_target(Lab *lab, int target, int flip, Worst *worst, bool report)
{
    Scratch *s = &lab->s;
    int w = s->width, h = s->height;
    LocalOutput *out = lab->image+OUTPUT, ref = lab->image[REF];
    Layer totals[REGIONS] = {0};
    int64_t direct[REGIONS][METHODS] = {{0}};
    unsigned rescues[METHODS] = {0};
    for (int y = 0; y < h; y += BLOCK)
        for (int x = 0; x < w; x += BLOCK) {
            ScaledBlock k = s->blocks[y/BLOCK*s->cols+x/BLOCK];
            unsigned local[METHODS] = {0}, global[METHODS] = {0}, fallback[METHODS] = {0};
            int64_t change = 0;
            bool background = false;
            verify_block(lab, x, y, k);
            for (int j = y; j < y+BLOCK && j < h; ++j)
                for (int i = x; i < x+BLOCK && i < w; ++i) {
                    int r = lab->mask[j*w+i];
                    int e[METHODS];
                    totals[FULL].samples += 3;
                    if (r)
                        totals[r].samples += 3;
                    for (int m = 0; m < METHODS; ++m) {
                        e[m] = error_at(out[m], ref, i, j);
                        totals[FULL].sae[m] += e[m];
                        if (r)
                            totals[r].sae[m] += e[m];
                        Decision d = out[m].decisions[j*w+i];
                        CHECK(d < DECISION_COUNT);
                        if (d == STATIONARY)
                            continue;
                        if (d == FALLBACK)
                            ++fallback[m];
                        else if (m == HALF_SEARCH ? k.coarse.confidence == STRONG :
                                 k.action[m] == MQ_INHERITED ||
                                 (k.action[m] != MQ_REJECTED && k.refined.confidence == STRONG))
                            ++local[m];
                        else {
                            CHECK(s->global.reliable);
                            ++global[m];
                            ++rescues[m];
                        }
                    }
                    if (r == BG) {
                        background = true;
                        change += e[CORRECTED]-e[ORIGINAL];
                    }
                }
            Worst candidate = {target, x, y, change};
            if (background && worse(candidate, *worst))
                *worst = candidate;
            if (k.action[CORRECTED] != MQ_UNCHANGED || change) {
                printf("%dx%d %s target=%d block=%d,%d seed=%+d,%+d winner=%+d,%+d "
                       "support=%u gap=%d action=%s background_delta=%+" PRId64,
                       w, h, orientation[flip], target, x, y, k.coarse.d.x, k.coarse.d.y,
                       k.refined.d.x, k.refined.d.y, k.support, k.refined.costs.second-k.refined.costs.best,
                       k.action[CORRECTED] == MQ_INHERITED ? "inherit" : "reject", change);
                for (int m = 0; m < METHODS; ++m)
                    printf(" %s=%u/%u/%u", methods[m], local[m], global[m], fallback[m]);
                puts("");
            }
        }

    if (report && totals[FG].samples)
        diagnose(lab, target, flip, totals);
    if (compare_policies) policy_report(lab,target,flip,totals,-1,-1);
    if (shared_motion && totals[FG].samples)
        shared_report(lab,lab->scene,target,totals,-1,-1);
    /* Independent channel-wise differences, including fallback pixels. */
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int r = lab->mask[y*w+x];
            for (int c = 0; c < 3; ++c) {
                int v = pixel(ref, x, y)[c];
                int corrected = abs(pixel(out[CORRECTED], x, y)[c]-v);
                for (int m = 0; m < METHODS; ++m) {
                    int delta = corrected-abs(pixel(out[m], x, y)[c]-v);
                    direct[FULL][m] += delta;
                    if (r)
                        direct[r][m] += delta;
                }
            }
        }
    for (int m = 0; m < METHODS; ++m) {
        CHECK(rescues[m] == s->rescues[m]);
        if (totals[FG].samples) {
            CHECK(totals[FG].samples+totals[BG].samples == totals[FULL].samples);
            CHECK(totals[FG].sae[m]+totals[BG].sae[m] == totals[FULL].sae[m]);
        }
    }
    for (int r = 0; r < REGIONS; ++r) {
        Layer l = totals[r];
        if (!l.samples)
            continue;
        printf("%dx%d %s target=%d region=%s samples=%" PRId64, w, h, orientation[flip],
               target, scaled_regions[r], l.samples);
        for (int m = 0; m < METHODS; ++m) {
            CHECK(direct[r][m] == l.sae[CORRECTED]-l.sae[m]);
            printf(" %s=%" PRId64 "/%.6f", methods[m], l.sae[m], (double)l.sae[m]/l.samples);
        }
        printf(" vs_original=%+" PRId64 " vs_veto=%+" PRId64 " vs_half=%+" PRId64 "%s\n",
               direct[r][ORIGINAL], direct[r][VETO_ONLY], direct[r][HALF_SEARCH],
               review(r, l) ? " REVIEW" : "");
    }
}

static void crops(Lab *lab, const char *dir, int flip, int x, int y)
{
    LocalOutput ref = lab->image[REF];
    for (int i = -1; i < 2*METHODS; ++i) {
        char path[1024];
        const char *name = i < 0 ? "reference" : methods[i/2];
        int n = snprintf(path, sizeof path, "%s/%dx%d-%s-%s%s.ppm", dir, lab->s.width,
                         lab->s.height, orientation[flip], name, i > 0 && i%2 ? "-error" : "");
        FILE *file = n >= 0 && (size_t)n < sizeof path ? fopen(path, "wb") : NULL;
        if (!file) {
            fprintf(stderr, "cannot open crop %s in %s\n", path, dir);
            exit(EXIT_FAILURE);
        }
        const char header[] = "P6\n24 24\n255\n";
        fputs(header, file);
        LocalOutput src = i < 0 ? ref : lab->image[OUTPUT+i/2];
        for (int j = y; j < y+24; ++j)
            for (int k = x; k < x+24; ++k)
                for (int c = 0; c < 3; ++c) {
                    int v = pixel(src, k, j)[c];
                    fputc(i > 0 && i%2 ? abs(v-pixel(ref, k, j)[c]) : v, file);
                }
        int failed = ferror(file);
        if (fclose(file) || failed) {
            fprintf(stderr, "cannot write crop %s\n", path);
            exit(EXIT_FAILURE);
        }
        file = fopen(path, "rb");
        if (!file) {
            fprintf(stderr, "cannot verify crop %s\n", path);
            exit(EXIT_FAILURE);
        }
        for (size_t j = 0; j < sizeof header-1; ++j)
            CHECK(fgetc(file) == header[j]);
        for (int j = 0; j < 24; ++j)
            for (int k = 0; k < 72; ++k) {
                int v = pixel(src, x, y+j)[k], r = pixel(ref, x, y+j)[k];
                CHECK(fgetc(file) == (i >= 0 && (i&1) ? abs(r-v) : v));
            }
        CHECK(fgetc(file) == EOF && !ferror(file) && !fclose(file));
    }
}

static void suite(int w, int h, const char *dir, bool report)
{
    Lab lab;
    setup(&lab, w, h);
    invalid(&lab);
    controls(&lab);
    for (int flip = 0; flip <= 1; ++flip) {
        Worst worst = {0};
        for (int target = 1; target <= 12; ++target) {
            fixture(&lab, target, flip);
            predict_lab(&lab);
            score_target(&lab, target, flip, &worst, report);
        }
        int x = worst.x < 8 ? 0 : worst.x-8, y = worst.y < 8 ? 0 : worst.y-8;
        if (x+24 > w) x = w-24;
        if (y+24 > h) y = h-24;
        printf("%dx%d %s worst target=%d block=%d,%d delta=%+" PRId64 " crop=%d,%d,24,24\n",
               w, h, orientation[flip], worst.target, worst.x, worst.y, worst.delta, x, y);
        if (dir || report || shared_motion || compare_policies) {
            fixture(&lab, worst.target, flip);
            predict_lab(&lab);
            if (report)
                trace_block(&lab, worst.target, flip, worst.x, worst.y);
            if (shared_motion)
                shared_report(&lab,lab.scene,worst.target,NULL,worst.x,worst.y);
            if (compare_policies) policy_report(&lab,worst.target,flip,NULL,worst.x,worst.y);
            if (dir)
                crops(&lab, dir, flip, x, y);
        }
    }
    cleanup(&lab);
}

int main(int argc, char **argv)
{
    bool large = false, report = false, stress = false, sparse = false;
    bool progressive = false, confidence = false;
    const char *dir = NULL;
    for (int i = 1; i < argc; ++i) {
        bool known = true;
        if (!strcmp(argv[i], "--720p") && !large)
            large = true;
        else if (!strcmp(argv[i], "--compare-confidence-pruning") && !confidence)
            confidence = true;
        else if (!strcmp(argv[i], "--compare-progressive-global") && !progressive)
            progressive = true;
        else if (!strcmp(argv[i], "--compare-sparse-global") && !sparse)
            sparse = true;
        else if (!strcmp(argv[i], "--stress-half-global") && !stress)
            stress = true;
        else if (!strcmp(argv[i], "--compare-policies") && !compare_policies)
            compare_policies = true;
        else if (!strcmp(argv[i], "--diagnose-shared-motion") && !shared_motion)
            shared_motion = true;
        else if (!strcmp(argv[i], "--diagnose-inheritance") && !report)
            report = true;
        else if (!strcmp(argv[i], "--crops") && !dir && i+1 < argc && argv[i+1][0] &&
                 argv[i+1][0] != '-')
            dir = argv[++i];
        else
            known = false;
        if (!known || stress+sparse+progressive+confidence > 1 ||
            ((stress || sparse || progressive || confidence) && (dir || report || shared_motion || compare_policies))) {
            fprintf(stderr, "usage: %s [--720p] [--compare-policies] [--diagnose-inheritance] [--diagnose-shared-motion] [--crops existing-directory]\n"
                            "       %s [--stress-half-global | --compare-sparse-global | --compare-progressive-global | --compare-confidence-pruning] [--720p]\n", argv[0], argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (sparse || progressive || confidence) {
        void (*compare)(int,int) = confidence ? confidence_suite :
                                   sparse ? sparse_suite : progressive_suite;
        puts("Synthetic CPU only. RGB SAE. Delta = candidate - full.");
        if (large)
            compare(1280,720);
        else {
            compare(127,73);
            compare(320,180);
        }
    } else if (stress) {
        puts("Synthetic CPU only. RGB SAE. Delta = reduced - full.");
        if (large)
            half_global_suite(1280,720);
        else {
            half_global_controls();
            half_global_suite(127,73);
            half_global_suite(320,180);
        }
    } else {
        puts("Synthetic CPU only. Scores SAE/MAE. Block counts local/global/fallback.");
        check_loss();
        check_composition();
        check_effect();
        if (large)
            suite(1280, 720, dir, report);
        else {
            legacy(report);
            suite(127, 73, dir, report);
            suite(320, 180, dir, report);
        }
    }
    if (fflush(stdout) || ferror(stdout)) {
        fprintf(stderr, "cannot write stdout\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
