#ifndef OPENFRAME_QUALITY_HYBRID_H
#define OPENFRAME_QUALITY_HYBRID_H

#include "robust.h"

typedef enum {
    KEPT, GLOBAL_PAIR, BORDER_A, BORDER_B, RECHECKED, TEMPORAL, SOURCE_COUNT
} Source;

/* Cumulative stages for paired comparisons in the host tests. */
typedef enum { SELECT_MOTION, COMPENSATE, RECOVER_BORDER, REVALIDATE, USE_HISTORY } Stage;

enum { GLOBAL_SAMPLES = (WIDTH - 2 * MARGIN) * (HEIGHT - 2 * MARGIN) * CHANNELS };

typedef struct {
    int exposure, cost;
} GlobalCandidate;

typedef struct {
    Shift d;
    int exposure;
    MotionCosts costs;
    bool reliable;
} GlobalEstimate;

/* Use fixed-size RGB8 endpoints. Optional candidates are in dy, dx order. */
GlobalEstimate estimate_global(const Image *a, const Image *b, bool compensate,
                               GlobalCandidate candidates[MOTION_CANDIDATES]);

typedef struct {
    Shift d;
    uint64_t end_us, interval_us;
    bool valid;
} MotionHistory;

typedef struct {
    uint8_t decisions[WIDTH * HEIGHT];
    uint8_t confidence[WIDTH * HEIGHT];
    uint8_t source[WIDTH * HEIGHT];
    int exposure;
} HybridMaps;

/* Use disjoint storage. Zero history at startup, on cuts and on view changes. */
bool predict_hybrid(const Image *a, const Image *b, Image *out, HybridMaps *maps,
                    MotionHistory *history, Stage stage);

#endif
