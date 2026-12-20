#ifndef OPENFRAME_SHARED_H
#define OPENFRAME_SHARED_H

#include "scaled.h"

typedef struct {
    int cost[MOTION_CANDIDATES], winner, runner;
    unsigned support;
    BlockEstimate estimate;
} Evidence;

typedef struct {
    Evidence part[4], shared;
} Group;

void rank_group(Group *g);
void partition(Group *g, LocalInput a, LocalInput b, int left, int top);

enum EvidenceKind { EMPTY, TIED, AGREES, DIFFERS, KINDS };
enum EvidenceKind evidence_kind(const Group *g, int q);
bool contributions(const Group *g, int alternative, int delta[4]);

typedef struct {
    int width, height, left, right, top, bottom, flip;
} Geometry;

typedef struct { unsigned fg, bg, mixed; } Coverage;
Coverage footprints(Geometry scene, int x, int y, Shift d, int endpoint);

enum Change { SAME, CONFIDENCE_ONLY, SEED };
enum Change seed_change(BlockEstimate shared, BlockEstimate replay);
ScaledBlock replay_block(LocalInput a, LocalInput b, int x, int y, GlobalEstimate global,
                         BlockEstimate own, LocalOutput out, unsigned *counts, unsigned *rescues);

enum { POLICY_A = METHODS, POLICY_B, POLICY_C, POLICIES };
BlockEstimate policy_motion(const ScaledBlock *k, const Group *g, int q, int method,
                            ConfidenceAction *action);

GlobalEstimate reduced_global(LocalInput a, LocalInput b, unsigned *positions);

#endif
