#include "live.h"
#include <string.h>

void drift_live_start(drift_live *app)
{
    drift_init(&app->game);
    app->sequence = 0;
    app->origin = app->previous = 0;
}

/* Invert the game's squared color encoding without a math library. */
static unsigned channel(float value)
{
    unsigned lo = 0, hi = 255;
    while (lo < hi) {
        unsigned m = (lo + hi) / 2;
        float edge = (m + .5f) / 255.f;
        if (value < edge * edge) hi = m;
        else lo = m + 1;
    }
    return lo;
}

int drift_live_frame(drift_live *app, uint64_t now, drift_sink sink, void *user)
{
    if (!app || !sink || (app->sequence && now <= app->previous)) return 0;
    if (!app->sequence) app->origin = now;
    uint64_t elapsed = now - app->origin;
    if (elapsed > UINT64_C(86400000000)) return 0;
    unsigned tick = (unsigned)(elapsed * 30 / 1000000);
    while (app->game.tick < tick) {
        drift_step(&app->game, drift_replay(app->game.tick));
        if (app->game.crashed) return 0;
    }
    drift_render(&app->game, app->rgba, app->depth, app->motion, app->display, app->hud);
    /* Center the playfield at an integer scale. Moving rails show elapsed
     * course distance even when two consecutive inputs share a game tick. */
    uint32_t line[DRIFT_WIDTH];
    unsigned scroll = (unsigned)(elapsed * 480 / 1000000);
    for (unsigned y = 0; y < DRIFT_HEIGHT; ++y) {
        if (y >= 28 && y < 1052 && (y - 28) % 8) {
            memcpy(app->pixels + y * DRIFT_WIDTH, line, sizeof line);
            continue;
        }
        unsigned glow = (y + 256 - (scroll & 255)) & 255;
        for (unsigned x = 0; x < DRIFT_WIDTH; ++x) {
            unsigned d = x < 960 ? x : 1919 - x;
            line[x] = 0xff091327u;
            if (d < 448 && (d % 80 < 12 || d > 419))
                line[x] = 0xff102039u + (glow / 4) * 0x010203u;
        }
        if (y >= 28 && y < 1052) for (unsigned x = 0; x < 128; ++x) {
            unsigned index = 4 * (((y - 28) / 8) * 128 + x);
            const float *color = (app->hud[index + 3] ? app->hud : app->display) + index;
            uint32_t rgb = 0xff000000u | (channel(color[0]) << 16) |
                           (channel(color[1]) << 8) | channel(color[2]);
            for (unsigned j = 0; j < 8; ++j) line[448 + 8*x + j] = rgb;
        }
        memcpy(app->pixels + y * DRIFT_WIDTH, line, sizeof line);
    }
    if (!sink(user, app->pixels, app->sequence, now)) return 0;
    app->previous = now;
    ++app->sequence;
    return 1;
}
