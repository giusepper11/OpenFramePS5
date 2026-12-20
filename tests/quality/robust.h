#ifndef OPENFRAME_QUALITY_ROBUST_H
#define OPENFRAME_QUALITY_ROBUST_H

#include "local.h"

enum { RESAMPLED = DECISION_COUNT, BLENDED, ROBUST_DECISIONS };
typedef enum { STRONG, WEAK, AMBIGUOUS, CONFIDENCE_COUNT } Confidence;
enum { MOTION_RADIUS = 2 * MARGIN, MOTION_DIAMETER = 2 * MOTION_RADIUS + 1,
       MOTION_CANDIDATES = MOTION_DIAMETER * MOTION_DIAMETER };

typedef struct {
    int best, second, ties;
} MotionCosts;

typedef struct {
    Shift d;
    MotionCosts costs;
    Confidence confidence;
} BlockEstimate;

/* Scan candidates in ascending dy, then dx. Return true for a new winner. */
bool rank_motion_cost(MotionCosts *costs, int cost);
Confidence block_confidence(MotionCosts costs, int samples);
/* Use fixed-size RGB8 endpoints and an aligned block origin within the image. */
BlockEstimate estimate_block(const Image *a, const Image *b, int left, int top);

static inline int floor_half(int n)
{
    return n / 2 - (n < 0 && n % 2 != 0);
}

/* Shared RGB8 sampling in half-pixel coordinates. */
bool sample_half(const Image *image, int x2, int y2, uint8_t rgb[CHANNELS]);

/* As for predict_adaptive, all writable buffers must be disjoint.
 * Confidence describes block motion even when the adaptive sample wins. */
bool predict_robust(const Image *a, const Image *b, Image *out,
                    uint8_t decisions[WIDTH * HEIGHT], uint8_t confidence[WIDTH * HEIGHT],
                    Workspace *work);

#endif
