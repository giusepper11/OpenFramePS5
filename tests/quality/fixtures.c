#include "quality.h"

const char *const scene_names[SCENE_COUNT] = {
    "static", "horizontal", "vertical", "diagonal", "hud", "cut", "split", "occluder",
    "subpixel", "repeated", "low_contrast", "noise", "lighting", "transparency",
    "crossing", "parallax", "cue_loss"
};

bool hud_pixel(int x, int y)
{
    return (x >= 31 && x <= 32 && y >= 18 && y <= 29) ||
           (x >= 26 && x <= 37 && y >= 23 && y <= 24);
}

bool ring_pixel(int x, int y)
{
    return !hud_pixel(x, y) &&
           ((x >= 29 && x <= 34 && y >= 16 && y <= 31) ||
            (x >= 24 && x <= 39 && y >= 21 && y <= 26));
}

enum { OCCLUDER_TOP = 16, OCCLUDER_SIZE = 16, OCCLUDER_STEP = 2 };

static int occluder_left(int index)
{
    return 12 + OCCLUDER_STEP * index;
}

void occluder_regions(int target, Region regions[3])
{
    int left = occluder_left(target), right = left + OCCLUDER_SIZE;
    int top = OCCLUDER_TOP, bottom = top + OCCLUDER_SIZE;
    /* Project the midpoint background in opposite directions to the two endpoints. */
    int strip = 2 * OCCLUDER_STEP;
    regions[0] = (Region){ left, top, right, bottom, REGION_RECTANGLE };
    regions[1] = (Region){ right, top, right + strip, bottom, REGION_RECTANGLE };
    regions[2] = (Region){ left - strip, top, left, bottom, REGION_RECTANGLE };
}

static void texture(int u, int v, uint8_t *p)
{
    p[0] = (uint8_t)(17 * u);
    p[1] = (uint8_t)(29 * v);
    p[2] = (uint8_t)(7 * u + 13 * v + 96 * ((u / 4 + v / 4) % 2));
}

/* At odd indices both texture coordinates lie exactly between texels. */
static void subpixel(int x, int y, int index, uint8_t *p)
{
    int u = x + 64 - (3 * index + 1) / 2;
    int v = y + 64 + index / 2;
    texture(u, v, p);
    if (index % 2) {
        uint8_t right[CHANNELS], down[CHANNELS], diagonal[CHANNELS];
        texture(u + 1, v, right);
        texture(u, v + 1, down);
        texture(u + 1, v + 1, diagonal);
        for (int c = 0; c < CHANNELS; ++c)
            p[c] = (uint8_t)((p[c] + right[c] + down[c] + diagonal[c] + 2) / 4);
    }
}

/* Hash absolute sample positions so seeking never advances a generator. */
static int noise_offset(int x, int y, int index, int c)
{
    uint32_t sample = (uint32_t)(((index * HEIGHT + y) * WIDTH + x) * CHANNELS + c);
    uint32_t h = (sample + 17u) * 0x9e3779b9u;
    h = (h ^ (h >> 16)) * 0x85ebca6bu;
    return (int)(h >> 28) - 8;
}

static void stress_pixel(Scene scene, int index, int x, int y, uint8_t *p)
{
    if (scene == CUE_LOSS) {
        int u = x - 3 * index;
        texture(64 + (u + 18) % 6, y + 64, p);
        if (u >= 54 && u < 57)
            p[0] = p[1] = p[2] = 255;
        return;
    }
    if (scene == REPEATED) {
        p[0] = p[1] = p[2] = (x + index) % 2 ? 255 : 0;
        return;
    }
    if (scene == CROSSING || scene == PARALLAX) {
        int warm = x - (12 + 4 * index);
        int u = x - (scene == CROSSING ? 36 - 4 * index : 4 + 3 * index);
        int v = y - (scene == CROSSING ? 20 : 8);
        int width = scene == CROSSING ? 16 : 38;
        int height = scene == CROSSING ? 16 : 32;
        if (scene == CROSSING && warm >= 0 && warm < 16 && y >= 12 && y < 28) {
            p[0] = 240;
            p[1] = (uint8_t)(64 + 8 * warm);
            p[2] = (uint8_t)(24 + 4 * (y - 12));
        } else if (u >= 0 && u < width && v >= 0 && v < height) {
            p[0] = (uint8_t)(24 + 4 * v);
            p[1] = (uint8_t)(96 + 3 * u);
            p[2] = 240;
        } else {
            texture(x + 64 + (scene == PARALLAX ? index : 0), y + 64, p);
        }
        return;
    }

    subpixel(x, y, index, p);
    int dx = x - (38 - 2 * index), dy = y - 24;
    static const int amber[CHANNELS] = { 255, 192, 32 };
    for (int c = 0; c < CHANNELS; ++c) {
        int value = p[c];
        if (scene == LOW_CONTRAST)
            value = 124 + value / 32;
        else if (scene == NOISE)
            value += noise_offset(x, y, index, c);
        else if (scene == LIGHTING)
            value += 12 * (index - 3);
        else if (scene == TRANSPARENCY && dx * dx + dy * dy <= 144)
            value = (value + amber[c] + 1) / 2;
        p[c] = (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value);
    }
}

void render(Scene scene, int index, Image *image)
{
    int dx = (scene == HORIZONTAL || scene == DIAGONAL || scene == HUD) ? 2 : 0;
    int dy = (scene == VERTICAL || scene == DIAGONAL) ? 2 : 0;
    int left = occluder_left(index);
    image->width = WIDTH;
    image->height = HEIGHT;
    image->time_us = (uint64_t)index * 1000000 / 60;
    if (scene >= SUBPIXEL) {
        for (int y = 0; y < HEIGHT; ++y)
            for (int x = 0; x < WIDTH; ++x)
                stress_pixel(scene, index, x, y, image->rgb[y][x]);
        return;
    }
    for (int y = 0; y < HEIGHT; ++y) {
        int row_dx = dx;
        if (scene == SPLIT)
            row_dx = y < HEIGHT / 2 ? 2 : -2;
        else if (scene == OCCLUDER)
            row_dx = -OCCLUDER_STEP;
        for (int x = 0; x < WIDTH; ++x) {
            bool foreground = scene == OCCLUDER && x >= left && x < left + OCCLUDER_SIZE &&
                              y >= OCCLUDER_TOP && y < OCCLUDER_TOP + OCCLUDER_SIZE;
            int u = foreground ? x - left + 64 : x + 64 - index * row_dx;
            int v = y + 64 - index * dy;
            uint8_t *p = image->rgb[y][x];
            p[0] = (uint8_t)(17 * u);
            p[1] = (uint8_t)(29 * v);
            p[2] = (uint8_t)(7 * u + 13 * v);
            if (scene == HUD && hud_pixel(x, y)) {
                p[0] = p[1] = p[2] = 255;
            } else if (foreground || (scene == CUT && index >= 3)) {
                for (int c = 0; c < CHANNELS; ++c)
                    p[c] = (uint8_t)(255 - p[c]);
            }
        }
    }
}

bool pair_crosses_cut(Scene scene, int target)
{
    return scene == CUT && target == 3;
}

static of_frame descriptor(const Image *image)
{
    of_frame frame = { OF_API_VERSION, (uint32_t)image->width, (uint32_t)image->height,
                       image->time_us, image->rgb, NULL, NULL };
    return frame;
}

/* Only an explicit history reset is expected to produce a real frame. */
bool plan_pair(const Image *a, const Image *b, of_plan *plan)
{
    of_frame current = descriptor(b), previous;
    if (a)
        previous = descriptor(a);
    if (of_plan_frame(a ? &previous : NULL, &current, plan) != OF_OK)
        return false;
    if (!a)
        return plan->path == OF_PRESENT_REAL && plan->timestamp_us == b->time_us;
    return plan->path == OF_COLOR_ONLY &&
           plan->timestamp_us == a->time_us + (b->time_us - a->time_us) / 2;
}
