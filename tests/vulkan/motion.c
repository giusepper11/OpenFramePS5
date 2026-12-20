#include "parity.h"
#include "hybrid.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

enum {
    STRIDE_A = WIDTH + 5, STRIDE_B = WIDTH + 9, GUARD = 7,
    BLOCK_COUNT = BLOCKS_X * BLOCKS_Y,
    BLOCK_ACTIVE = BLOCK_COUNT * BLOCK_WORDS,
    CANDIDATE_ACTIVE = MOTION_CANDIDATES * CANDIDATE_WORDS
};

typedef struct {
    uint32_t blocks[BLOCK_ACTIVE + GUARD];
    uint32_t candidates[CANDIDATE_ACTIVE + GUARD];
    uint32_t summary[SUMMARY_WORDS + GUARD];
} MotionOutput;

typedef struct {
    Compute *compute;
    bool inject_mismatch;
    unsigned pairs;
    uint32_t a[STRIDE_A * HEIGHT], b[STRIDE_B * HEIGHT];
    MotionOutput output;
} MotionRun;

static const char *const block_fields[BLOCK_WORDS] = {
    "dx", "dy", "best cost", "runner-up cost", "gap", "ties", "confidence"
};
static const char *const candidate_fields[CANDIDATE_WORDS] = { "exposure", "cost" };
static const char *const summary_fields[SUMMARY_WORDS] = {
    "dx", "dy", "exposure", "best cost", "runner-up cost", "gap", "ties", "reliability"
};

static bool compare_record(const char *pass, const char *name, const char *location,
                           const char *const *fields, const int *expected,
                           const uint32_t *actual, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        if (actual[i] == (uint32_t)expected[i])
            continue;
        int32_t value;
        memcpy(&value, &actual[i], sizeof(value));
        fprintf(stderr, "Mismatch %s case %s%s %s: expected %d, got %" PRId32 "\n",
                pass, name, location, fields[i], expected[i], value);
        return false;
    }
    return true;
}

static bool guards_intact(const char *pass, const char *name, const uint32_t *words, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (words[i] == GUARD_WORD)
            continue;
        fprintf(stderr, "Mismatch %s case %s guard word %zu: expected 0x%08" PRIx32
                        ", got 0x%08" PRIx32 "\n", pass, name, i, GUARD_WORD, words[i]);
        return false;
    }
    return true;
}

static bool compare_blocks(const MotionRun *run, const char *name, const Image *a, const Image *b)
{
    for (int y = 0; y < BLOCKS_Y; ++y) {
        for (int x = 0; x < BLOCKS_X; ++x) {
            BlockEstimate block = estimate_block(a, b, x * BLOCK, y * BLOCK);
            int expected[BLOCK_WORDS] = {
                block.d.x, block.d.y, block.costs.best, block.costs.second,
                block.costs.second - block.costs.best, block.costs.ties, block.confidence
            };
            if (run->inject_mismatch && x == 0 && y == 0)
                ++expected[2];
            char location[40];
            snprintf(location, sizeof(location), " block (%d,%d)", x, y);
            const uint32_t *actual = run->output.blocks + (y * BLOCKS_X + x) * BLOCK_WORDS;
            if (!compare_record("block search", name, location, block_fields, expected, actual, BLOCK_WORDS))
                return false;
        }
    }
    return true;
}

static bool compare_global(const MotionOutput *out, const char *name, const Image *a, const Image *b)
{
    GlobalCandidate candidates[MOTION_CANDIDATES];
    GlobalEstimate result = estimate_global(a, b, true, candidates);
    for (int i = 0; i < MOTION_CANDIDATES; ++i) {
        char location[40];
        snprintf(location, sizeof(location), " D=(%d,%d)", i % MOTION_DIAMETER - MOTION_RADIUS,
                 i / MOTION_DIAMETER - MOTION_RADIUS);
        const int expected[CANDIDATE_WORDS] = { candidates[i].exposure, candidates[i].cost };
        if (!compare_record("global score", name, location, candidate_fields, expected,
                            out->candidates + i * CANDIDATE_WORDS, CANDIDATE_WORDS))
            return false;
    }
    const int expected[SUMMARY_WORDS] = {
        result.d.x, result.d.y, result.exposure, result.costs.best, result.costs.second,
        result.costs.second - result.costs.best, result.costs.ties, result.reliable
    };
    return compare_record("global reduction", name, "", summary_fields, expected, out->summary, SUMMARY_WORDS);
}

static void fill_guard(uint32_t *words, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        words[i] = GUARD_WORD;
}

static MotionBuffers motion_buffers(MotionRun *run, const Dispatch *layout)
{
    return (MotionBuffers){
        run->a, run->b, run->output.blocks, run->output.candidates, run->output.summary,
        layout->stride_a * layout->height, layout->stride_b * layout->height,
        BLOCK_ACTIVE + GUARD, CANDIDATE_ACTIVE + GUARD, SUMMARY_WORDS + GUARD
    };
}

static bool compare_pair(MotionRun *run, const char *name, const Image *a, const Image *b, bool padded)
{
    const Dispatch layout = {
        .width = WIDTH, .height = HEIGHT,
        .stride_a = padded ? STRIDE_A : WIDTH, .stride_b = padded ? STRIDE_B : WIDTH
    };
    const MotionBuffers buffers = motion_buffers(run, &layout);
    fill_guard(run->a, buffers.words_a);
    fill_guard(run->b, buffers.words_b);
    pack_frame(a, run->a, layout.stride_a);
    pack_frame(b, run->b, layout.stride_b);
    if (compute_motion(run->compute, &layout, &buffers) != DISPATCH_OK) {
        fprintf(stderr, "Motion dispatch failed for case %s\n", name);
        return false;
    }
    const MotionOutput *out = &run->output;
    if (!compare_blocks(run, name, a, b) || !compare_global(out, name, a, b) ||
        !guards_intact("block search", name, out->blocks + BLOCK_ACTIVE, GUARD) ||
        !guards_intact("global score", name, out->candidates + CANDIDATE_ACTIVE, GUARD) ||
        !guards_intact("global reduction", name, out->summary + SUMMARY_WORDS, GUARD))
        return false;
    ++run->pairs;
    return true;
}

static bool check_motion_pair(void *context, const char *name, const Image *a, const Image *b)
{
    return compare_pair(context, name, a, b, false);
}

static bool reject_layout(MotionRun *run, const char *name, Dispatch layout, MotionBuffers buffers)
{
    MotionOutput *out = &run->output;
    fill_guard(out->blocks, BLOCK_ACTIVE + GUARD);
    fill_guard(out->candidates, CANDIDATE_ACTIVE + GUARD);
    fill_guard(out->summary, SUMMARY_WORDS + GUARD);
    if (compute_motion(run->compute, &layout, &buffers) != DISPATCH_INVALID) {
        fprintf(stderr, "Motion dispatch did not reject %s\n", name);
        return false;
    }
    return guards_intact("block search", name, out->blocks, BLOCK_ACTIVE + GUARD) &&
           guards_intact("global score", name, out->candidates, CANDIDATE_ACTIVE + GUARD) &&
           guards_intact("global reduction", name, out->summary, SUMMARY_WORDS + GUARD);
}

static bool check_invalid(MotionRun *run)
{
    const Dispatch layout = { .width = WIDTH, .height = HEIGHT, .stride_a = STRIDE_A, .stride_b = STRIDE_B };
    const MotionBuffers buffers = motion_buffers(run, &layout);
    Dispatch bad = layout;
    bad.height--;
    if (!reject_layout(run, "unsupported height", bad, buffers))
        return false;
    bad = layout;
    bad.stride_b = WIDTH - 1;
    if (!reject_layout(run, "short input stride", bad, buffers))
        return false;
    MotionBuffers short_range = buffers;
    --short_range.words_a;
    if (!reject_layout(run, "short input range", layout, short_range))
        return false;
    short_range = buffers;
    short_range.words_blocks = BLOCK_ACTIVE - 1;
    if (!reject_layout(run, "short block output range", layout, short_range))
        return false;
    short_range = buffers;
    short_range.words_candidates = CANDIDATE_ACTIVE - 1;
    if (!reject_layout(run, "short candidate output range", layout, short_range))
        return false;
    short_range = buffers;
    short_range.words_summary = SUMMARY_WORDS - 1;
    return reject_layout(run, "short summary output range", layout, short_range);
}

static bool check_confidence(MotionRun *run, const char *name, int slope, int bias, Confidence level)
{
    Image a = { .width = WIDTH, .height = HEIGHT }, b = a;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            a.rgb[y][x][0] = b.rgb[y][x][0] = (uint8_t)(slope * x % 200);
            a.rgb[y][x][1] = b.rgb[y][x][1] = (uint8_t)(6 * y % 192);
            a.rgb[y][x][2] = 64;
            b.rgb[y][x][2] = (uint8_t)(64 + bias);
        }
    }
    if (!compare_pair(run, name, &a, &b, false))
        return false;
    // Block (2,2) and its full search range avoid the ramp wraps.
    const int best = bias * BLOCK * BLOCK, gap = slope * BLOCK * BLOCK;
    const int expected[BLOCK_WORDS] = { 0, 0, best, best + gap, gap, 1, level };
    const uint32_t *actual = run->output.blocks + (2 * BLOCKS_X + 2) * BLOCK_WORDS;
    return compare_record("block search", name, " block (2,2)", block_fields, expected, actual, BLOCK_WORDS);
}

static bool check_controls(MotionRun *run)
{
    Image a, b, light_a, light_b;
    render(SUBPIXEL, 0, &a);
    render(SUBPIXEL, 2, &b);
    render(LIGHTING, 0, &light_a);
    render(LIGHTING, 2, &light_b);
    if (!check_invalid(run) || !compare_pair(run, "padded subpixel", &a, &b, true))
        return false;
    const MotionOutput first = run->output;
    if (!compare_pair(run, "reversed lighting", &light_b, &light_a, false) ||
        !compare_pair(run, "repeated padded subpixel", &a, &b, true))
        return false;
    if (memcmp(first.blocks, run->output.blocks, sizeof(first.blocks)) ||
        memcmp(first.candidates, run->output.candidates, sizeof(first.candidates)) ||
        memcmp(first.summary, run->output.summary, sizeof(first.summary))) {
        fputs("Motion records changed after an unrelated submission.\n", stderr);
        return false;
    }

    memset(a.rgb, 128, sizeof(a.rgb));
    for (int y = 0; y < HEIGHT; ++y)
        memset(b.rgb[y], y < HEIGHT / 2 ? 120 : 136, sizeof(b.rgb[y]));
    if (!compare_pair(run, "lower median", &a, &b, false))
        return false;
    const int median[CANDIDATE_WORDS] = { -8, 8 * GLOBAL_SAMPLES };
    if (!compare_record("global score", "lower median", " D=(0,0)", candidate_fields, median,
                        run->output.candidates + MOTION_CANDIDATES / 2 * CANDIDATE_WORDS,
                        CANDIDATE_WORDS))
        return false;
    memset(b.rgb, 120, sizeof(b.rgb));
    return compare_pair(run, "uniform full tie", &a, &b, false) &&
           check_confidence(run, "gap below threshold", 5, 18, AMBIGUOUS) &&
           check_confidence(run, "exact gap and residual limits", 6, 18, STRONG) &&
           check_confidence(run, "residual above threshold", 6, 19, WEAK);
}

static void print_counts(const char *group, unsigned pairs)
{
    printf("Synthetic motion %s: %u pairs, %u block records, %u global candidates, "
           "%u global summaries, %u output guard words match\n", group, pairs,
           pairs * BLOCK_COUNT, pairs * MOTION_CANDIDATES, pairs, pairs * 3 * GUARD);
}

bool check_motion_parity(Compute *compute, bool inject_mismatch)
{
    MotionRun run = { .compute = compute, .inject_mismatch = inject_mismatch };
    if (!check_protocol_pairs(check_motion_pair, &run))
        return false;
    print_counts("protocol 5", run.pairs);
    run.pairs = 0;
    if (!check_controls(&run))
        return false;
    print_counts("controls", run.pairs);
    return true;
}
