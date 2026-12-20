#ifndef OPENFRAME_SPARSE_H
#define OPENFRAME_SPARSE_H

#include "scaled.h"

typedef enum { FIXED_PHASE, ROTATING_PHASE, HASH_PRIMARY, HASH_SECONDARY } Pattern;
enum { FINALISTS = 12 };

/* Cell coordinates relative to the common interior. */
Shift sparse_position(Layout layout, Pattern pattern, int col, int row);
Shift sparse_shift(int index);

typedef struct {
    GlobalCandidate table[MOTION_CANDIDATES];
    GlobalEstimate direct;
    unsigned support;
} Screen;

void sparse_screen(LocalInput a, LocalInput b, Pattern pattern, Screen *screen);

typedef enum { INCONCLUSIVE, ACCEPTED, AMBIGUOUS_ZERO, TOO_COSTLY } Verdict;
typedef struct {
    GlobalEstimate best;
    Verdict verdict;
    int bound, unseen, examined;
    uint64_t rereads;
} Certificate;

typedef GlobalCandidate (*Trial)(void *context, int index);
Certificate certify(const Screen *s, unsigned positions, Trial trial, void *context);

Certificate sparse_verify(const Screen *s, LocalInput a, LocalInput b);

enum { CONTROL, DIRECT_0, VERIFIED_0, DIRECT_1, VERIFIED_1, PATHS };
typedef struct {
    GlobalEstimate motion[PATHS];
    Certificate cert[2];
    unsigned used[PATHS], support;
} SparseRun;

void render_global_paths(Scratch *s, LocalInput a, LocalInput b,
                         LocalOutput *out, SparseRun *run, int paths);

const char *sparse_compare(Scratch *s, LocalInput a, LocalInput b,
                           LocalOutput out[PATHS], SparseRun *run);

enum { PERIODIC_CONTROL = 4, PATCH_CONTROL, FOCUSED_CASES };
void sparse_fixture(LocalOutput images[3], int id);

enum { LAYER_COUNT = 7 };
extern const char *const scaled_regions[LAYER_COUNT];
void layered_fixture(LocalOutput frames[3], uint8_t *mask, int target, int flip);
void sparse_suite(int w, int h);

#endif
