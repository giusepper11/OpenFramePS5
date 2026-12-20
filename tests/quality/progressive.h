#ifndef OPENFRAME_PROGRESSIVE_H
#define OPENFRAME_PROGRESSIVE_H

#include "sparse.h"
#include "progress_work.h"

typedef struct { Shift point[6]; int count; } Anchors;
typedef struct {
    Shift point[70];
    int count, width, height;
} Pilot;

Anchors extrema(LocalInput a);
Pilot pilot(Layout l, Shift d, Anchors anchors);
typedef void (*Visit)(void *, int, int);
void visit_phase(const Pilot *p, int phase, Visit visit, void *context);

GlobalCandidate prefix_cost(const int hist[511], int samples);
bool can_prune(int lower, int best, int64_t samples);
bool bounded_prune(int lower, int best, int64_t samples);
GlobalEstimate bounded_search(LocalInput a, LocalInput b, ProgressWork *work);
bool confident(int best, int second, int64_t samples);
GlobalEstimate progressive_search(LocalInput a, LocalInput b, bool anchored, ProgressWork *work);
const char *progressive_compare(Scratch *s, LocalInput a, LocalInput b,
                                LocalOutput *out, SparseRun *run, ProgressWork work[2]);
typedef struct {
    unsigned reached[64], depth, changes, rank, cap_stops, before_change, opportunities;
    int first_cost;
} SearchStats;
const char *confidence_compare(Scratch *s, LocalInput a, LocalInput b, LocalOutput *out,
                               SparseRun *run, ProgressWork work[2], SearchStats stats[2]);
void confidence_suite(int w, int h);
void progressive_suite(int w, int h);
#endif
