#include "workload.h"
#include "progress_work.h"

#include <stddef.h>

enum { BLOCK = 8, SHIFTS = 289, REFINEMENTS = 9, MOTION_BYTES = 32,
       GLOBAL_BYTES = SHIFTS * 16, HISTORY_BYTES = 256 };

static uint64_t ceil_div(uint64_t n, uint64_t d)
{
    return n / d + (n % d != 0);
}

/* Accumulate count * size without ever forming an overflowing product. */
static int accumulate(uint64_t *total, uint64_t count, uint64_t size)
{
    if (count && size > (UINT64_MAX - *total) / count)
        return 0;
    *total += count * size;
    return 1;
}

const char *workload_peak(uint64_t per_slot, uint64_t slots, uint64_t history,
                          uint64_t *peak)
{
    if (!peak || !slots)
        return "missing peak output or zero slots";
    if (!accumulate(&history, slots, per_slot))
        return "peak storage overflow";
    *peak = history;
    return NULL;
}

static int count_search(const WorkloadInput *in, WorkloadEstimate *e)
{
    if (!accumulate(&e->blocks, ceil_div(e->search_width, BLOCK),
                    ceil_div(e->search_height, BLOCK)) ||
        !accumulate(&e->candidates, e->blocks, SHIFTS))
        return 0;

    /* Every displacement uses the same four-pixel interior. */
    uint64_t interior = 0;
    if (!accumulate(&interior, e->global_width - 8, e->global_height - 8) ||
        !accumulate(&e->global_comparisons, interior, SHIFTS))
        return 0;

    return in->mode != HIERARCHICAL_SEARCH ||
           (accumulate(&e->refinement_blocks, ceil_div(in->width, BLOCK),
                       ceil_div(in->height, BLOCK)) &&
            accumulate(&e->refinement_candidates, e->refinement_blocks, REFINEMENTS));
}

static const char *storage(const WorkloadInput *in, WorkloadEstimate *e,
                           uint64_t pixels, uint64_t pyramid)
{
    uint64_t image = 0, per_slot = 0;
    e->history = HISTORY_BYTES;
    if (!accumulate(&image, in->height, in->stride) ||
        !accumulate(&e->borrowed, image, 3) ||
        (in->diagnostics && !accumulate(&e->diagnostics, pixels, 4)))
        return "image storage overflow";

    /* Search releases the pyramid and global table before refinement.
       Visibility consumes only the last motion field and emits packed offsets. */
    uint64_t search = pyramid, refine = e->evidence_bytes, visibility = 0;
    if (!accumulate(&search, 1, e->evidence_bytes) ||
        !accumulate(&search, 1, e->rank_bytes))
        return "evidence storage overflow";
    uint64_t final_blocks = e->refinement_blocks ? e->refinement_blocks : e->blocks;
    if (!accumulate(&search, e->blocks, MOTION_BYTES) ||
        !accumulate(&search, 1, GLOBAL_BYTES) ||
        !accumulate(&refine, e->blocks, MOTION_BYTES) ||
        !accumulate(&refine, e->refinement_blocks, MOTION_BYTES) ||
        !accumulate(&visibility, final_blocks, MOTION_BYTES) ||
        !accumulate(&visibility, pixels, 4))
        return "scratch storage overflow";
    e->scratch = search > refine ? search : refine;
    if (visibility > e->scratch)
        e->scratch = visibility;

    per_slot = e->borrowed;
    if (!accumulate(&per_slot, 1, e->diagnostics) ||
        !accumulate(&per_slot, 1, e->scratch))
        return "slot storage overflow";
    return workload_peak(per_slot, in->slots, e->history, &e->peak);
}

static int traffic(WorkloadEstimate *e, uint64_t pixels, uint64_t pyramid)
{
    uint64_t *read_bytes = &e->reads, *written = &e->writes;
    const unsigned block_reads = BLOCK * BLOCK * 8; /* Two packed samples per lane. */

    /* One history transfer in each direction. Downsampling reads active texels. */
    *read_bytes = *written = e->history;
    if (pyramid && (!accumulate(read_bytes, pixels, 8) ||
                    !accumulate(written, 1, pyramid)))
        return 0;

    /* Search, global reduction, then one coarse seed per refined block. */
    if (!accumulate(written, 1, e->evidence_bytes) ||
        !accumulate(read_bytes, e->refinement_blocks, e->evidence_bytes ? 4 : 0) ||
        !accumulate(read_bytes, e->candidates, block_reads) ||
        !accumulate(read_bytes, e->global_comparisons, 8) ||
        !accumulate(read_bytes, 1, GLOBAL_BYTES) ||
        !accumulate(written, 1, GLOBAL_BYTES) ||
        !accumulate(written, e->blocks, MOTION_BYTES) ||
        !accumulate(read_bytes, e->refinement_blocks, MOTION_BYTES) ||
        !accumulate(read_bytes, e->refinement_candidates, block_reads) ||
        !accumulate(written, e->refinement_blocks, MOTION_BYTES))
        return 0;

    /* Visibility reads motion and two colors. Reconstruction reads one
       visibility word and four packed texels from each endpoint. */
    return accumulate(read_bytes, pixels, MOTION_BYTES + 8) &&
           accumulate(written, pixels, 4) &&
           accumulate(read_bytes, pixels, 4 + 8 * 4) &&
           accumulate(written, pixels, 4) &&
           accumulate(written, 1, e->diagnostics);
}

const char *workload_estimate(const WorkloadInput *input, WorkloadEstimate *output)
{
    return workload_policy(input, input && input->mode == FULL_SEARCH ? 1 : 2, 0, output);
}

static const char *estimate(const WorkloadInput *input, unsigned global_scale, int independent,
                            enum GlobalMode mode, unsigned finalists, WorkloadEstimate *output)
{
    WorkloadEstimate e = {0};
    uint64_t pixels = 0, reduced_pixels = 0, pyramid = 0;
    if (!input || !output)
        return "missing workload input or output";
    if (!input->width || !input->height || !input->slots)
        return "zero extent or slot count";
    if (input->stride / 4 < input->width)
        return "stride too short for packed pixels";
    if (input->mode != FULL_SEARCH && input->mode != HALF_SEARCH &&
        input->mode != HIERARCHICAL_SEARCH)
        return "unknown search mode";

    uint64_t scale = input->mode == FULL_SEARCH ? 1 : 2;
    e.search_width = ceil_div(input->width, scale);
    e.search_height = ceil_div(input->height, scale);
    if ((global_scale != 1 && global_scale != 2) ||
        (input->mode == FULL_SEARCH && global_scale != 1) ||
        (independent && input->mode != HIERARCHICAL_SEARCH))
        return "unsupported policy or global scale";
    e.global_width = ceil_div(input->width, global_scale);
    e.global_height = ceil_div(input->height, global_scale);
    if (e.search_width <= 8 || e.search_height <= 8 ||
        e.global_width <= 8 || e.global_height <= 8)
        return "empty global search interior";
    if (!accumulate(&pixels, input->width, input->height) ||
        !count_search(input, &e))
        return "search workload overflow";
    if (mode != GLOBAL_FULL) {
        uint64_t n = e.global_comparisons/SHIFTS;
        if (!accumulate(&e.support,ceil_div(input->width-8,2),ceil_div(input->height-8,2)) ||
            !accumulate(&e.screening,e.support,SHIFTS) ||
            !accumulate(&e.rescoring,n,finalists))
            return "sparse workload overflow";
        e.global_comparisons = e.screening;
        if (!accumulate(&e.global_comparisons,1,e.rescoring))
            return "global comparison overflow";
        if (mode == GLOBAL_VERIFIED) {
            /* Local top-13 keys (cost and index), first omitted included.
             * At most min(i,13) key comparisons on insertion i. */
            e.rank_bytes = 13*8;
            e.rank_tests = 13*SHIFTS-13*14/2;
        }
    }
    if (independent) {
        /* The clipped interior starts at a quadrant boundary. One packed
         * decision word per shared group survives through refinement. */
        uint64_t supported = 0;
        if (!accumulate(&supported, ceil_div(e.search_width-8, 4),
                        ceil_div(e.search_height-8, 4)) ||
            !accumulate(&e.rankings, supported, SHIFTS) ||
            !accumulate(&e.evidence_bytes, e.blocks, 4))
            return "quadrant workload overflow";
    }
    if (scale == 2 &&
        (!accumulate(&reduced_pixels, e.search_width, e.search_height) ||
         !accumulate(&pyramid, reduced_pixels, 8)))
        return "pyramid storage overflow";

    const char *error = storage(input, &e, pixels, pyramid);
    if (error)
        return error;
    if (!traffic(&e, pixels, pyramid))
        return "logical traffic overflow";
    *output = e;
    return NULL;
}

const char *workload_policy(const WorkloadInput *input, unsigned global_scale, int independent,
                            WorkloadEstimate *output)
{
    return estimate(input,global_scale,independent,GLOBAL_FULL,0,output);
}

const char *workload_sparse(const WorkloadInput *input, enum GlobalMode mode,
                            unsigned finalists, WorkloadEstimate *output)
{
    if (!input || !output || input->mode != HALF_SEARCH ||
        (mode != GLOBAL_FULL && mode != GLOBAL_DIRECT && mode != GLOBAL_VERIFIED) ||
        finalists > 12 || (mode != GLOBAL_VERIFIED && finalists))
        return "invalid sparse mode or finalist count";
    WorkloadEstimate e;
    const char *error = estimate(input,1,0,mode,finalists,&e);
    if (error) return error;
    uint64_t n = 0, full = 0;
    if (!accumulate(&n,input->width-8,input->height-8) || !accumulate(&full,n,SHIFTS))
        return "full comparison overflow";
    e.global_limit = full/10*3 + full%10*3/10;
    if (mode == GLOBAL_FULL) {
        e.support = n;
        e.screening = full;
    }
    *output = e;
    return NULL;
}

static int valid_trace(const ProgressWork *t, uint64_t n, uint64_t cap,
                       uint64_t scan, uint64_t phase_max)
{
    uint64_t visited = (uint64_t)t->complete+t->pruned;
    if (!t->complete || visited+t->skipped != SHIFTS ||
        !t->winner_at || t->winner_at > t->complete ||
        (t->skipped && t->complete < 2) || t->scanned != scan ||
        t->tests < SHIFTS-1 || t->tests > SHIFTS*(SHIFTS-1)/2 ||
        t->moves > t->tests || t->tests-t->moves > SHIFTS-1 ||
        t->replay < visited*64 || t->replay > visited*cap ||
        t->pilot < t->replay+t->skipped*64ULL ||
        t->pilot > t->replay+t->skipped*cap ||
        t->phases > visited*n-t->pruned-t->replay ||
        t->phases < t->complete*(n-cap) ||
        !t->largest || t->largest > phase_max || t->largest > t->phases ||
        t->reductions < SHIFTS+visited || t->reductions > SHIFTS+65*visited)
        return 0;
    uint64_t batches = t->reductions-SHIFTS-visited;
    return batches <= t->phases && batches*t->largest >= t->phases;
}

const char *progress_cost(uint64_t w, uint64_t h, enum ProgressOrder order,
                          const ProgressWork *t, ProgressCost *out)
{
    /* Bound products, including the conservative histogram traffic, to
       the estimator's synthetic domain. Half Search needs a 9x9 field. */
    if (!out || w < 17 || h < 17 || w > UINT32_MAX || h > UINT32_MAX ||
        w*h > UINT32_MAX || order < EXACT_FULL || order > EXTREMA_FIRST ||
        (order == EXACT_FULL && t)) return "invalid progressive workload";
    WorkloadInput input = {w,h,4*w,1,HALF_SEARCH,0};
    WorkloadEstimate e;
    const char *error = workload_sparse(&input,GLOBAL_FULL,0,&e);
    if (error) return error;
    uint64_t n = e.support, full = e.global_comparisons;
    ProgressCost c = {.comparisons=full,.blocks=e.candidates,.limit=e.global_limit,
                      .temporary=511*4,.reductions=SHIFTS};
    uint64_t histograms = SHIFTS;
    if (order != EXACT_FULL) {
        uint64_t cap = order == EXTREMA_FIRST ? 70 : 64;
        c.scanned = order == EXTREMA_FIRST ? (w-16)*(h-16) : 0;
        if (t && !valid_trace(t,n,cap,c.scanned,ceil_div(w-8,8)*ceil_div(h-8,8)))
            return "inconsistent progressive trace";
        c.pilot = t ? t->pilot : SHIFTS*cap;
        c.comparisons = c.pilot+(t ? t->replay+t->phases : full);
        c.reductions = t ? t->reductions : SHIFTS*66;
        c.tests = t ? t->tests : SHIFTS*(SHIFTS-1)/2;
        c.moves = t ? t->moves : c.tests;
        histograms += t ? SHIFTS-t->skipped : SHIFTS;
        c.temporary += 70*(8+4)+6*8+6*4;
    }
    e.rank_bytes = c.temporary;
    e.borrowed = 0; /* Recompute storage with the live histogram. */
    error = storage(&input,&e,w*h,8*e.search_width*e.search_height);
    if (error) return error;
    c.peak = e.peak;
    c.margin = (int64_t)c.limit-(int64_t)c.comparisons;
    /* Two full-bin reads per reduction bound the median and SAE scans. */
    c.histogram_reads = 12*c.comparisons+2*511*4*c.reductions;
    c.histogram_writes = 12*c.comparisons+511*4*histograms;
    c.reads = e.reads-8*full+8*c.comparisons+4*c.scanned+16*c.tests+c.histogram_reads;
    c.writes = e.writes+16*c.moves+c.histogram_writes;
    *out = c;
    return NULL;
}
