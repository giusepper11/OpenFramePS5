#include "progressive.h"
#include <limits.h>

Anchors extrema(LocalInput a)
{
    Anchors result = {0};
    int lo[3] = {256,256,256}, hi[3] = {-1,-1,-1};
    for (int y = 8; y < a.layout.height-8; ++y)
        for (int x = 8; x < a.layout.width-8; ++x) {
            const uint8_t *rgb = texel(a,x,y);
            result.count = 6;
            for (int c = 0; c < 3; ++c) {
                if (rgb[c] < lo[c]) {
                    lo[c] = rgb[c];
                    result.point[2*c] = (Shift){x,y};
                }
                if (rgb[c] > hi[c]) {
                    hi[c] = rgb[c];
                    result.point[2*c+1] = (Shift){x,y};
                }
            }
        }
    return result;
}

static void append_point(Pilot *p, int x, int y)
{
    for (int i = 0; i < p->count; ++i)
        if (p->point[i].x == x && p->point[i].y == y) return;
    p->point[p->count++] = (Shift){x,y};
}

Pilot pilot(Layout l, Shift d, Anchors anchors)
{
    Pilot p = {.width=l.width-8, .height=l.height-8};
    for (int i = 0; i < anchors.count; ++i)
        append_point(&p,anchors.point[i].x+floor_half(d.x),
                         anchors.point[i].y+floor_half(d.y));
    for (int j = 0; j < 8; ++j)
        for (int i = 0; i < 8; ++i)
            append_point(&p,4+(2*i+1)*p.width/16,4+(2*j+1)*p.height/16);
    return p;
}

/* Phase -1 replays the pilot. For each later phase only rows containing
 * pilot positions need a skip list. */
void visit_phase(const Pilot *p, int phase, Visit visit, void *context)
{
    if (phase < 0) {
        for (int i = 0; i < p->count; ++i)
            visit(context,p->point[i].x,p->point[i].y);
        return;
    }
    int skip[70], count = 0;
    for (int i = 0; i < p->count; ++i) {
        Shift q = p->point[i];
        if ((q.x-4)%8+8*((q.y-4)%8) != phase) continue;
        int key = (q.y-4)*p->width+q.x-4, j = count++;
        while (j && skip[j-1] > key) {
            skip[j] = skip[j-1];
            --j;
        }
        skip[j] = key;
    }
    int next = 0;
    for (int y = phase/8; y < p->height; y += 8)
        for (int x = phase%8; x < p->width; x += 8) {
            if (next < count && skip[next] == y*p->width+x) ++next;
            else visit(context,x+4,y+4);
        }
}

/* scratch_init bounds 510 * 3 * width * height by INT_MAX, including
 * every partial sum. Use wide products before returning the host score. */
GlobalCandidate prefix_cost(const int hist[511], int samples)
{
    int center = 0, count = 0;
    while ((count += hist[center]) < (samples+1)/2) ++center;
    int64_t cost = 0;
    for (int i = 0; i < 511; ++i)
        cost += (int64_t)hist[i]*(i < center ? center-i : i-center);
    return (GlobalCandidate){center-255,(int)cost};
}

typedef struct {
    LocalInput a,b;
    int ax, ay, bx, by;
    int hist[511], positions;
} Residuals;

static void observe(void *context, int x, int y)
{
    Residuals *r = context;
    const uint8_t *a = texel(r->a,x+r->ax,y+r->ay);
    const uint8_t *b = texel(r->b,x+r->bx,y+r->by);
    for (int c = 0; c < CHANNELS; ++c) ++r->hist[255+b[c]-a[c]];
    ++r->positions;
}

static Residuals begin(LocalInput a, LocalInput b, Shift d)
{
    int x = -floor_half(d.x), y = -floor_half(d.y);
    return (Residuals){.a=a,.b=b,.ax=x,.ay=y,.bx=x+d.x,.by=y+d.y};
}

bool can_prune(int lower, int best, int64_t samples)
{
    return best == 0 ? lower > 0 : lower >= best+2*samples;
}

bool bounded_prune(int lower, int best, int64_t samples)
{
    if (best == INT_MAX) return false;
    return can_prune(lower,best > 9*samples ? (int)(9*samples) : best,samples);
}

bool confident(int best, int second, int64_t samples)
{
    return best <= 9*samples && can_prune(second,best,samples);
}

typedef struct { int cost, index; } Key;

static GlobalEstimate search(LocalInput a, LocalInput b, bool anchored, bool bounded,
                             ProgressWork *work, SearchStats *stats)
{
    if (stats) *stats = (SearchStats){0};
    Anchors anchors = anchored ? extrema(a) : (Anchors){0};
    int n = (a.layout.width-8)*(a.layout.height-8);
    int64_t samples = 3LL*n;
    *work = (ProgressWork){0};
    if (anchors.count) work->scanned = (a.layout.width-16)*(a.layout.height-16);
    Key keys[MOTION_CANDIDATES];
    for (int i = 0; i < MOTION_CANDIDATES; ++i) {
        Shift d = sparse_shift(i);
        Pilot p = pilot(a.layout,d,anchors);
        Residuals r = begin(a,b,d);
        visit_phase(&p,-1,observe,&r);
        work->pilot += r.positions;
        ++work->reductions;
        int cost = prefix_cost(r.hist,3*r.positions).cost;
        int j = i;
        while (j) {
            ++work->tests;
            if (keys[j-1].cost <= cost) break;
            keys[j] = keys[j-1];
            ++work->moves;
            --j;
        }
        keys[j] = (Key){cost,i};
    }

    GlobalEstimate g = {.costs={INT_MAX,INT_MAX,0}};
    int winner = MOTION_CANDIDATES;
    for (int i = 0; i < MOTION_CANDIDATES; ++i) {
        if (stats && g.costs.second != INT_MAX && g.costs.best > 0 &&
            g.costs.best <= 9*samples && g.costs.second-g.costs.best < 2*samples)
            ++stats->opportunities;
        int index = keys[i].index;
        Shift d = sparse_shift(index);
        Pilot p = pilot(a.layout,d,anchors);
        Residuals r = begin(a,b,d);
        for (int phase = -1; phase < 64; ++phase) {
            int before = r.positions;
            visit_phase(&p,phase,observe,&r);
            unsigned added = r.positions-before;
            if (stats && phase >= 0) {
                ++stats->reached[phase];
                if ((unsigned)phase+1 > stats->depth) stats->depth = phase+1;
            }
            if (!added) continue;
            if (phase < 0) work->replay += added;
            else {
                work->phases += added;
                if (added > work->largest) work->largest = added;
            }
            ++work->reductions;
            GlobalCandidate t = prefix_cost(r.hist,3*r.positions);
            if (r.positions == n) {
                ++work->complete;
                if (rank_motion_cost(&g.costs,t.cost) ||
                    (t.cost == g.costs.best && index < winner)) {
                    if (stats) {
                        stats->rank = i+1;
                        if (!i) stats->first_cost = t.cost;
                        else {
                            if (!stats->changes) stats->before_change = stats->cap_stops;
                            ++stats->changes;
                        }
                    }
                    winner = index;
                    work->winner_at = work->complete;
                    g.d = d;
                    g.exposure = t.exposure;
                }
                break;
            }
            /* A later incumbent can only lower the threshold. */
            if (bounded ? bounded_prune(t.cost,g.costs.best,samples)
                        : can_prune(t.cost,g.costs.best,samples)) {
                if (stats && !can_prune(t.cost,g.costs.best,samples)) ++stats->cap_stops;
                ++work->pruned;
                break;
            }
        }
        if (!g.costs.second) {
            work->skipped = MOTION_CANDIDATES-i-1;
            break;
        }
    }
    /* Only complete rivals contribute to observed second and ties. */
    g.reliable = confident(g.costs.best,g.costs.second,samples);
    return g;
}

GlobalEstimate progressive_search(LocalInput a, LocalInput b, bool anchored, ProgressWork *work)
{
    return search(a,b,anchored,false,work,NULL);
}

GlobalEstimate bounded_search(LocalInput a, LocalInput b, ProgressWork *work)
{
    return search(a,b,true,true,work,NULL);
}

static const char *compare(Scratch *s, LocalInput a, LocalInput b, LocalOutput *out,
                           SparseRun *run, ProgressWork work[2], SearchStats *stats)
{
    if (!run || !work || !s || s->width < 17 || s->height < 17 ||
        s->width > 1280 || s->height > 720) return "invalid progressive storage or extent";
    const char *error = scaled_prepare(s,a,b,out,3);
    if (error) return error;
    *run = (SparseRun){0};
    if (stats) {
        run->motion[1] = search(a,b,true,false,work,stats);
        run->motion[2] = search(a,b,true,true,work+1,stats+1);
    } else {
        run->motion[1] = progressive_search(a,b,false,work);
        run->motion[2] = progressive_search(a,b,true,work+1);
    }
    render_global_paths(s,a,b,out,run,3);
    return NULL;
}

const char *progressive_compare(Scratch *s, LocalInput a, LocalInput b,
                                LocalOutput *out, SparseRun *run, ProgressWork work[2])
{
    return compare(s,a,b,out,run,work,NULL);
}

const char *confidence_compare(Scratch *s, LocalInput a, LocalInput b, LocalOutput *out,
                               SparseRun *run, ProgressWork work[2], SearchStats stats[2])
{
    if (!stats) return "missing search diagnostics";
    return compare(s,a,b,out,run,work,stats);
}
