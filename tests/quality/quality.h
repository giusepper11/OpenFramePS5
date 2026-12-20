#ifndef OPENFRAME_QUALITY_H
#define OPENFRAME_QUALITY_H

#include <openframe/openframe.h>
#include <stdbool.h>

enum { WIDTH = 64, HEIGHT = 48, CHANNELS = 3, MARGIN = 4, LAST_FRAME = 6 };

typedef struct {
    int width, height;
    uint64_t time_us;
    uint8_t rgb[HEIGHT][WIDTH][CHANNELS];
} Image;

typedef enum { STILL, HORIZONTAL, VERTICAL, DIAGONAL, HUD, CUT,
               SPLIT, OCCLUDER, SUBPIXEL, REPEATED, LOW_CONTRAST,
               NOISE, LIGHTING, TRANSPARENCY, CROSSING, PARALLAX,
               CUE_LOSS, SCENE_COUNT } Scene;

extern const char *const scene_names[SCENE_COUNT];
bool hud_pixel(int x, int y);
bool ring_pixel(int x, int y);
void render(Scene scene, int index, Image *image);
bool pair_crosses_cut(Scene scene, int target);
bool plan_pair(const Image *a, const Image *b, of_plan *plan);

typedef enum { REPEAT, BLEND, MOTION, METHOD_COUNT } Method;
typedef struct { int x, y; } Shift;
Shift predict(Method method, const Image *a, const Image *b, Image *out);

typedef enum { REGION_RECTANGLE, REGION_HUD, REGION_RING } RegionMask;
typedef struct {
    int x0, y0, x1, y1;
    RegionMask mask;
} Region;

typedef struct {
    uint64_t samples, sae, sse;
    unsigned max_abs;
} Score;

extern const Region full, interior, overlay;
extern const Region ring, upper, lower;
void occluder_regions(int target, Region regions[3]);
bool score(const Image *prediction, const Image *reference, Region region, Score *out);

#endif
