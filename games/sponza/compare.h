#ifndef SP_COMPARE_H
#define SP_COMPARE_H
#include <stdint.h>
#include "../../src/radv/hud.h"

enum { SP_UP=1, SP_FG=2, SP_NATIVE=4, SP_W=1920, SP_H=1080, SP_OUT_W=2*SP_W, SP_OUT_H=2*SP_H };
enum { SP_HUD_ROWS=192, SP_TILE_COLS=(SP_OUT_W+127)/128,
       SP_TILE_WORDS=SP_TILE_COLS*((SP_OUT_H+127)/128)*16384 };
typedef struct {
    unsigned mode, held, capped, hidden, failed;
    unsigned saved, locked, sharpness;
    unsigned notice, notice_frames;
    unsigned real, shown, real10, shown10, samples;
    uint64_t since;
} sp_compare;

int sp_buttons(sp_compare *c, unsigned buttons);
void sp_confirm(sp_compare *c, uint64_t now, int generated);
void sp_jitter(unsigned frame, float jitter[2]);
void sp_hud_data(const sp_compare *c, struct radv_hud *hud, int demo);
void sp_hud(const sp_compare *c, uint32_t *pixels, int demo);
/* dst is a 64-byte-aligned VideoOut buffer of at least SP_TILE_WORDS words. */
void sp_scanout(uint32_t *dst, const uint32_t *src, const sp_compare *c, int demo);
unsigned sp_scanout_errors(const uint32_t *tiles, const uint32_t *linear);
unsigned sp_tile_index(unsigned x,unsigned y);
#endif
