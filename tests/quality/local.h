#ifndef OPENFRAME_QUALITY_LOCAL_H
#define OPENFRAME_QUALITY_LOCAL_H

#include "quality.h"

enum { BLOCK = 8, BLOCKS_X = WIDTH / BLOCK, BLOCKS_Y = HEIGHT / BLOCK };
typedef enum { STATIONARY, MATCHED, A_ONLY, B_ONLY, FALLBACK, DECISION_COUNT } Decision;
typedef enum { RGB8 = 1 } Format;

typedef struct {
    int width, height;
    Format format;
    size_t stride, bytes;
} Layout;

typedef struct {
    const uint8_t *data;
    Layout layout;
    uint64_t time_us;
} LocalInput;

typedef struct {
    uint8_t *data;
    Layout layout;
    uint64_t time_us;
    uint8_t *decisions;
    size_t decision_bytes;
} LocalOutput;

typedef struct {
    Shift d;
    bool supported;
} BlockMotion;

typedef struct {
    BlockMotion blocks[BLOCKS_Y][BLOCKS_X];
} Workspace;

/* Borrow all storage for one call. Writable ranges must be disjoint.
 * On failure, leave the output, decision map and workspace untouched. */
bool local_midpoint(LocalInput a, LocalInput b, LocalOutput *out,
                    Workspace *work, size_t work_bytes);

/* Adapter for the laboratory's tightly packed images. */
bool predict_local(const Image *a, const Image *b, Image *out,
                   uint8_t decisions[WIDTH * HEIGHT], Workspace *work);
bool predict_adaptive(const Image *a, const Image *b, Image *out,
                      uint8_t decisions[WIDTH * HEIGHT], Workspace *work);

#endif
