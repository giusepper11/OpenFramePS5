#ifndef OPENFRAME_MOTION_QUALITY_H
#define OPENFRAME_MOTION_QUALITY_H

#include "hybrid.h"

enum { MQ_FULL, MQ_HALF, MQ_HIERARCHICAL, MQ_COUNT };

typedef struct {
    Image image;
    BlockEstimate blocks[BLOCKS_Y][BLOCKS_X];
    unsigned counts[DECISION_COUNT], global_rescues;
    uint8_t decisions[WIDTH * HEIGHT];
} MotionPrediction;

/* Supply disjoint outputs. All fields use original A-to-B pixel units.
 * MATCHED counts bilateral samples. Global rescues overlap the sample counts. */
bool compare_motion(const Image *a, const Image *b, MotionPrediction out[MQ_COUNT]);

typedef struct {
    unsigned minimum; /* Common pixels per refinement block, before counting channels. */
    bool veto, inherit;
} ConfidencePolicy;

typedef enum { MQ_UNCHANGED, MQ_REJECTED, MQ_INHERITED, MQ_ACTIONS } ConfidenceAction;

typedef struct {
    unsigned counts[MQ_ACTIONS], support[BLOCKS_Y][BLOCKS_X];
    ConfidenceAction actions[BLOCKS_Y][BLOCKS_X];
} ConfidenceReport;

/* Output order for this experiment only: half, hierarchical, corrected.
 * The corrected block keeps the refined costs and shift with effective confidence. */
bool compare_confidence(const Image *a, const Image *b, ConfidencePolicy policy,
                        MotionPrediction out[MQ_COUNT], ConfidenceReport *report);
unsigned refinement_support(int left, int top, Shift seed);
ConfidenceAction confidence_action(BlockEstimate coarse, BlockEstimate refined,
                                   unsigned support, ConfidencePolicy policy);

/* Focused controls use native-size endpoints, aligned block origins and
 * doubled coarse seeds. Zero ties means no common support for refinement. */
void downsample_motion(const Image *src, Image *half);
BlockEstimate refine_motion(const Image *a, const Image *b, int left, int top, Shift seed);
void reconstruct_motion(const Image *a, const Image *b, GlobalEstimate global,
                        MotionPrediction *out);

#endif
