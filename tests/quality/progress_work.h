#ifndef OPENFRAME_PROGRESS_WORK_H
#define OPENFRAME_PROGRESS_WORK_H

#include <stdint.h>

typedef struct {
    uint64_t pilot, replay, phases, largest, reductions, tests, moves, scanned;
    unsigned complete, pruned, skipped, winner_at;
} ProgressWork;

typedef struct {
    uint64_t comparisons, limit, reads, writes, peak, blocks, temporary;
    int64_t margin;
    uint64_t scanned, pilot, reductions, tests, moves, histogram_reads, histogram_writes;
} ProgressCost;

enum ProgressOrder { EXACT_FULL, UNIFORM_GRID, EXTREMA_FIRST };
/* One tight RGBA slot. NULL trace requests the conservative envelope. */
const char *progress_cost(uint64_t w, uint64_t h, enum ProgressOrder order,
                          const ProgressWork *trace, ProgressCost *out);
#endif
