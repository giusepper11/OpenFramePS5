#ifndef DRIFT_LIVE_H
#define DRIFT_LIVE_H
#include "game.h"
#include <stdint.h>

enum { DRIFT_WIDTH = 1920, DRIFT_HEIGHT = 1080 };
typedef struct {
    drift_game game;
    unsigned sequence;
    uint64_t origin, previous;
    float rgba[64*64*4], depth[64*64], motion[64*64*2];
    float display[128*128*4], hud[128*128*4];
    uint32_t pixels[DRIFT_WIDTH*DRIFT_HEIGHT];
} drift_live;

/* The sink borrows the final composited BGRA8 surface for one call. */
typedef int (*drift_sink)(void *, const uint32_t *, unsigned, uint64_t);
void drift_live_start(drift_live *);
int drift_live_frame(drift_live *, uint64_t now_us, drift_sink, void *);
#endif
