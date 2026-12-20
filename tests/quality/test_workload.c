#include "workload.h"
#include "progress_work.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void check_search(void)
{
    /* 64x48 has 8x6 blocks and 56x40 global samples per shift.
       127x73 rounds up to 16x10 blocks, or 8x5 at half resolution. */
    static const struct {
        WorkloadInput input;
        uint64_t width, height, blocks, candidates, refined, refinements, global;
        uint64_t scratch, reads, writes;
    } cases[] = {
        {{64, 48, 256, 1, FULL_SEARCH, 0},
         64, 48, 48, 13872, 0, 0, 647360, 13824, 12519696, 30992},
        {{64, 48, 256, 1, HALF_SEARCH, 0},
         32, 24, 12, 3468, 0, 0, 110976, 12672, 2926352, 35984},
        {{64, 48, 256, 1, HIERARCHICAL_SEARCH, 0},
         32, 24, 12, 3468, 48, 432, 110976, 13824, 3149072, 37520},
        {{127, 73, 508, 1, FULL_SEARCH, 0},
         127, 73, 160, 46240, 0, 0, 2235415, 42204, 42267676, 84168},
        {{127, 73, 508, 1, HALF_SEARCH, 0},
         64, 37, 40, 11560, 0, 0, 469336, 38364, 10457052, 99272},
        {{127, 73, 508, 1, HIERARCHICAL_SEARCH, 0},
         64, 37, 40, 11560, 160, 1440, 469336, 42204, 11199452, 104392}
    };
    WorkloadEstimate e;
    size_t i;
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        CHECK(!workload_estimate(&cases[i].input, &e));
        CHECK(e.search_width == cases[i].width && e.search_height == cases[i].height);
        CHECK(e.blocks == cases[i].blocks && e.candidates == cases[i].candidates);
        CHECK(e.refinement_blocks == cases[i].refined);
        CHECK(e.refinement_candidates == cases[i].refinements);
        CHECK(e.global_comparisons == cases[i].global);
        CHECK(e.scratch == cases[i].scratch);
        CHECK(e.reads == cases[i].reads && e.writes == cases[i].writes);
    }
}

static void check_storage(void)
{
    WorkloadInput input = {17, 17, 68, 1, HALF_SEARCH, 0};
    WorkloadEstimate serial, overlap;
    uint64_t peak;
    CHECK(!workload_peak(1024, 1, 256, &peak) && peak == 1280);
    CHECK(!workload_peak(1024, 2, 256, &peak) && peak == 2304);
    CHECK(!workload_estimate(&input, &serial));
    /* At this extent the two 9x9 images and motion records dominate. */
    CHECK(serial.scratch == 8 * 81 + 32 * 4 + 16 * 289);
    CHECK(serial.borrowed == 3 * 17 * 68 && serial.history == 256);
    CHECK(serial.diagnostics == 0);
    CHECK(serial.peak == serial.borrowed + serial.scratch + 256);

    input.stride += 4;
    input.slots = 2;
    CHECK(!workload_estimate(&input, &overlap));
    CHECK(overlap.borrowed == serial.borrowed + 3 * 17 * 4);
    CHECK(overlap.peak == 2 * (overlap.borrowed + serial.scratch) + 256);
    CHECK(overlap.reads == serial.reads && overlap.writes == serial.writes);
    peak = overlap.peak;
    input.diagnostics = 1;
    CHECK(!workload_estimate(&input, &overlap));
    CHECK(overlap.diagnostics == 4 * 17 * 17);
    CHECK(overlap.peak == peak + 2 * overlap.diagnostics);
    CHECK(overlap.reads == serial.reads);
    CHECK(overlap.writes == serial.writes + overlap.diagnostics);
}

static void check_invalid(void)
{
    static const WorkloadInput invalid[] = {
        {0, 48, 256, 1, FULL_SEARCH, 0},
        {64, 0, 256, 1, FULL_SEARCH, 0},
        {64, 48, 256, 0, FULL_SEARCH, 0},
        {64, 48, 255, 1, FULL_SEARCH, 0},
        {16, 48, 64, 1, HALF_SEARCH, 0},
        {64, 48, UINT64_MAX, 1, FULL_SEARCH, 0},
        {64, 48, 256, UINT64_MAX, FULL_SEARCH, 0},
        {UINT64_MAX, 48, UINT64_MAX, 1, FULL_SEARCH, 0},
        {100000000, 100000000, 400000000, 1, FULL_SEARCH, 0},
        /* Counts and storage fit, but combined logical reads exceed 64 bits. */
        {70000000, 70000000, 280000000, 1, FULL_SEARCH, 0}
    };
    WorkloadEstimate out;
    unsigned char sentinel[sizeof out];
    uint64_t peak = 123;
    size_t i;
    memset(sentinel, 0xa5, sizeof sentinel);
    memcpy(&out, sentinel, sizeof out);
    for (i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        const char *error = workload_estimate(&invalid[i], &out);
        CHECK(error && *error);
        CHECK(!memcmp(&out, sentinel, sizeof out));
    }
    CHECK(workload_peak(UINT64_MAX, 1, 1, &peak) && peak == 123);
    CHECK(workload_peak(UINT64_MAX, 2, 0, &peak) && peak == 123);
}

static void check_policies(void)
{
    WorkloadInput in = {17,17,68,1,HIERARCHICAL_SEARCH,0};
    WorkloadEstimate a, b;
    CHECK(!workload_policy(&in,2,0,&a) && !a.rankings && !a.evidence_bytes);
    CHECK(!workload_policy(&in,2,1,&b));
    CHECK(b.global_comparisons == 289 && b.rankings == 289 && b.evidence_bytes == 16);
    CHECK(b.reads == a.reads+9*4 && b.writes == a.writes+16 && b.peak == a.peak+16);
    in.slots = 2;
    CHECK(!workload_policy(&in,1,1,&a));
    CHECK(a.global_comparisons == 81*289 && a.peak == 2*(b.peak-256)+256);
    CHECK(a.reads == b.reads+80*289*8);
    in = (WorkloadInput){127,73,508,1,HIERARCHICAL_SEARCH,0};
    CHECK(!workload_policy(&in,2,1,&b));
    CHECK(b.global_width == 64 && b.global_height == 37 && b.rankings == 14*8*289);
    CHECK(b.evidence_bytes == 40*4 && b.global_comparisons == 56*29*289);
    CHECK(workload_policy(&in,0,1,&b) && workload_policy(&in,3,0,&b));
    in.slots = UINT64_MAX;
    CHECK(workload_policy(&in,2,1,&b) && b.evidence_bytes == 160);
}

static void check_sparse(void)
{
    WorkloadInput in = {127,73,508,1,HALF_SEARCH,0};
    WorkloadEstimate f, d, v;
    CHECK(!workload_sparse(&in,GLOBAL_FULL,0,&f));
    CHECK(!workload_sparse(&in,GLOBAL_DIRECT,0,&d));
    CHECK(f.support == 7735 && d.support == 1980 && f.global_limit == 670624);
    CHECK(f.reads-d.reads == (7735-1980)*289*8 && f.writes == d.writes);
    for (unsigned k = 0; k <= 12; ++k) {
        CHECK(!workload_sparse(&in,GLOBAL_VERIFIED,k,&v));
        CHECK(v.rank_bytes == 104 && v.rank_tests == 3666 && v.peak == f.peak);
        CHECK(v.candidates == f.candidates && v.screening == 289*1980);
        CHECK(v.rescoring == k*7735 && v.global_comparisons == 289*1980+k*7735);
        CHECK(v.reads == d.reads+8*v.rescoring && v.writes == d.writes);
    }
    CHECK(v.global_comparisons == 665040);
    WorkloadInput small = {17,17,68,1,HALF_SEARCH,0};
    CHECK(!workload_sparse(&small,GLOBAL_DIRECT,0,&d));
    CHECK(!workload_sparse(&small,GLOBAL_VERIFIED,12,&f) && f.peak == d.peak+104);
    CHECK(workload_sparse(&in,GLOBAL_VERIFIED,13,&v));
    CHECK(workload_sparse(&in,GLOBAL_DIRECT,1,&v));
    in.stride = 507;
    CHECK(workload_sparse(&in,GLOBAL_DIRECT,0,&v));
    in.width = 8;
    CHECK(workload_sparse(&in,GLOBAL_VERIFIED,12,&v));
    in.width = UINT64_MAX/4;
    in.stride = UINT64_MAX;
    CHECK(workload_sparse(&in,GLOBAL_VERIFIED,12,&v) && v.global_comparisons == 665040);
}

static void check_progress(void)
{
    ProgressCost f,g,a;
    CHECK(!progress_cost(1280,720,EXACT_FULL,NULL,&f));
    CHECK(!progress_cost(1280,720,UNIFORM_GRID,NULL,&g));
    CHECK(!progress_cost(1280,720,EXTREMA_FIRST,NULL,&a));
    CHECK(f.comparisons == 261736896 && f.limit == 78521068);
    CHECK(g.margin == f.margin-289*64 && a.margin == f.margin-289*70);
    CHECK(a.scanned == 1264*704 && a.blocks == f.blocks && !g.scanned);
    CHECK(f.peak == 14861056 && a.peak == f.peak && g.peak == f.peak);
    CHECK(a.reads-g.reads == 4*a.scanned+20*289*6);
    CHECK(a.writes-g.writes == 12*289*6);
    CHECK(!progress_cost(17,17,EXACT_FULL,NULL,&f));
    CHECK(!progress_cost(17,17,EXTREMA_FIRST,NULL,&a));
    CHECK(a.peak-f.peak == 912);
    CHECK(progress_cost(16,17,EXTREMA_FIRST,NULL,&a));
    CHECK(progress_cost(UINT64_MAX,17,UNIFORM_GRID,NULL,&a));
    CHECK(progress_cost(1280,720,65,NULL,&a));
}

int main(void)
{
    check_progress();
    check_sparse();
    check_policies();
    check_search();
    check_storage();
    check_invalid();
    return EXIT_SUCCESS;
}
