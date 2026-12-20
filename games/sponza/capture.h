#ifndef SP_CAPTURE_H
#define SP_CAPTURE_H
#include "compare.h"

enum { SP_VIEW_BASE=300 };

typedef struct {
    unsigned set, slot, sample, mode, sharpness, locked;
} sp_capture;

/* A nonzero set owns mode, sharpness and camera lock until finish. */
int sp_begin(sp_capture *a, sp_compare *c, unsigned requested_set);
unsigned sp_next_view(sp_capture *a, sp_compare *c, unsigned after);
void sp_finish(sp_capture *a, sp_compare *c);
/* 0 continues, 1 switches profile, 2 completes, -1 signals a write error. */
int sp_collect(sp_capture *a, sp_compare *c, const uint32_t *pixels);
#endif
