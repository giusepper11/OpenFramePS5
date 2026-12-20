#ifndef OPENFRAME_TESTS_WORKLOAD_H
#define OPENFRAME_TESTS_WORKLOAD_H

#include <stdint.h>

enum WorkloadMode { FULL_SEARCH, HALF_SEARCH, HIERARCHICAL_SEARCH };

typedef struct {
    uint64_t width, height, stride, slots;
    enum WorkloadMode mode;
    int diagnostics;
} WorkloadInput;

typedef struct {
    uint64_t search_width, search_height;
    uint64_t blocks, candidates, refinement_blocks, refinement_candidates;
    uint64_t global_comparisons, global_width, global_height;
    uint64_t rankings, evidence_bytes;
    uint64_t support, screening, rescoring, global_limit, rank_bytes, rank_tests;
    /* Per-slot allocations except for shared history and the combined peak. */
    uint64_t borrowed, history, scratch, diagnostics, peak;
    uint64_t reads, writes; /* Logical bytes per pair. */
} WorkloadEstimate;

/* NULL on success. On failure return a diagnostic and leave output untouched. */
const char *workload_peak(uint64_t per_slot, uint64_t slots, uint64_t history,
                          uint64_t *peak);
const char *workload_estimate(const WorkloadInput *input, WorkloadEstimate *output);

/* Global scale is 1 or 2. Independent rankings apply to hierarchical search. */
const char *workload_policy(const WorkloadInput *input, unsigned scale, int independent,
                            WorkloadEstimate *output);

enum GlobalMode { GLOBAL_FULL, GLOBAL_DIRECT, GLOBAL_VERIFIED };
const char *workload_sparse(const WorkloadInput *input, enum GlobalMode mode,
                            unsigned finalists, WorkloadEstimate *output);

#endif
