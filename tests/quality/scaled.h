#ifndef OPENFRAME_SCALED_H
#define OPENFRAME_SCALED_H

#include "motion_quality.h"
#include "motion_view.h"

enum { HALF_SEARCH, ORIGINAL, CORRECTED, VETO_ONLY, METHODS };
typedef struct {
    BlockEstimate coarse, refined;
    unsigned support;
    ConfidenceAction action[METHODS];
} ScaledBlock;

typedef struct {
    int width, height, cols, rows;
    LocalInput half[2];
    ScaledBlock *blocks;
    GlobalEstimate global;
    unsigned counts[METHODS][DECISION_COUNT], rescues[METHODS];
} Scratch;

bool scratch_init(Scratch *s, int w, int h);
void scratch_free(Scratch *s);
void scaled_reduce(LocalInput src, LocalInput dst);
void half_global_controls(void);
void half_global_suite(int w, int h);
/* Disjoint caller buffers, one decision byte per active pixel. */
const char *scaled_prepare(Scratch *s, LocalInput a, LocalInput b, LocalOutput *out, int count);
const char *scaled_compare(Scratch *s, LocalInput a, LocalInput b, LocalOutput out[METHODS]);

void render_block(LocalInput a, LocalInput b, int x, int y, GlobalEstimate global,
                  ScaledBlock *k, int method, LocalOutput out, unsigned *counts,
                  unsigned *rescues);

#endif
