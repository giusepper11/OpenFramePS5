#ifndef OPENFRAME_RADV_HUD_H
#define OPENFRAME_RADV_HUD_H
#include <stdint.h>

/* Display-space overlay. Coordinates are absolute pixels, colors 0xAARRGGBB.
 * Panel RGB channels are additive over one eighth of the encoded scene
 * (maximum 224 each). A zero width hides the entire overlay.
 * Four rows of 256 columns, each with seven bits, top pixel in bit zero.
 * Scale expands each glyph pixel equally on both axes. Pitch is in pixels. */
struct radv_hud {
    uint32_t x,y,width,height;
    uint32_t panel,accent,stripe,scale;
    uint32_t left,top,pitch,reserved;
    uint32_t colors[4];
    uint32_t columns[4][256];
};

#endif
