#include "quality.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void test_seeking(void)
{
    Image saved[LAST_FRAME + 1], frame;
    for (int s = SUBPIXEL; s < SCENE_COUNT; ++s) {
        for (int i = 0; i <= LAST_FRAME; ++i)
            render((Scene)s, i, &saved[i]);
        for (int i = LAST_FRAME; i >= 0; --i) {
            memset(&frame, 0xa5, sizeof(frame));
            render((Scene)s, i, &frame);
            CHECK(frame.width == WIDTH && frame.height == HEIGHT);
            CHECK(frame.time_us == (uint64_t)i * 1000000 / 60);
            CHECK(memcmp(frame.rgb, saved[i].rgb, sizeof(frame.rgb)) == 0);
        }
    }
}

static void test_motion(int t)
{
    Image a, b, mid;
    render(SUBPIXEL, t - 1, &a);
    render(SUBPIXEL, t + 1, &b);
    render(SUBPIXEL, t, &mid);
    for (int y = 1; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH - 3; ++x)
            CHECK(memcmp(a.rgb[y][x], b.rgb[y - 1][x + 3], CHANNELS) == 0);

    /* Reconstruct from A alone wherever the full footprint is available. */
    for (int y = 0; y < HEIGHT - 1; ++y)
        for (int x = 2; x < WIDTH; ++x)
            for (int c = 0; c < CHANNELS; ++c) {
                int sum = a.rgb[y][x - 2][c] + a.rgb[y][x - 1][c] +
                          a.rgb[y + 1][x - 2][c] + a.rgb[y + 1][x - 1][c];
                CHECK(mid.rgb[y][x][c] == (sum + 2) / 4);
            }

    render(REPEATED, t - 1, &a);
    render(REPEATED, t + 1, &b);
    render(REPEATED, t, &mid);
    CHECK(memcmp(a.rgb, b.rgb, sizeof(a.rgb)) == 0);
    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x)
            for (int c = 0; c < CHANNELS; ++c) {
                CHECK(a.rgb[y][x][c] == (x % 2) * 255);
                CHECK(mid.rgb[y][x][c] == 255 - a.rgb[y][x][c]);
            }
}

static int clipped(int value)
{
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

static void test_appearance(int i)
{
    static const int amber[] = { 255, 192, 32 };
    static const int noise_at_probe[][CHANNELS] = {
        { 7, 6, -7 }, { -7, 6, -5 }, { -1, -3, 6 }, { 6, -5, -2 },
        { 0, 0, 4 }, { 2, 3, -1 }, { 4, 5, 5 }
    };
    Image clean, contrast, noise, lighting, glass;
    render(SUBPIXEL, i, &clean);
    render(LOW_CONTRAST, i, &contrast);
    render(NOISE, i, &noise);
    render(LIGHTING, i, &lighting);
    render(TRANSPARENCY, i, &glass);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int dx = x + 2 * i - 38, dy = y - 24;
            bool inside = dx * dx + dy * dy <= 12 * 12;
            for (int c = 0; c < CHANNELS; ++c) {
                int p = clean.rgb[y][x][c];
                CHECK(contrast.rgb[y][x][c] == 124 + p / 32);
                int delta = noise.rgb[y][x][c] - p;
                CHECK(delta >= -8 && delta <= 7);
                if (x == 21 && y == 9)
                    CHECK(noise.rgb[y][x][c] == clipped(p + noise_at_probe[i][c]));
                CHECK(lighting.rgb[y][x][c] == clipped(p - 36 + 12 * i));
                CHECK(glass.rgb[y][x][c] == (inside ? (p + amber[c] + 1) / 2 : p));
            }
        }
    }
}

static void test_layers(int i)
{
    Image texture, crossing, parallax;
    render(SUBPIXEL, 0, &texture);
    render(CROSSING, i, &crossing);
    render(PARALLAX, i, &parallax);
    int overlap = 0;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int a = x - 4 * i, b = x + 4 * i;
            bool front = a >= 12 && a < 28 && y >= 12 && y < 28;
            bool back = b >= 36 && b < 52 && y >= 20 && y < 36;
            overlap += front && back;
            const uint8_t *p = crossing.rgb[y][x];
            if (front)
                CHECK(p[0] == 240 && p[1] == 64 + 8 * (a - 12) && p[2] == 24 + 4 * (y - 12));
            else if (back)
                CHECK(p[0] == 24 + 4 * (y - 20) && p[1] == 96 + 3 * (b - 36) && p[2] == 240);
            else
                CHECK(memcmp(p, texture.rgb[y][x], CHANNELS) == 0);

            p = parallax.rgb[y][x];
            int u = x - 3 * i;
            if (u >= 4 && u < 42 && y >= 8 && y < 40)
                CHECK(p[0] == 24 + 4 * (y - 8) && p[1] == 96 + 3 * (u - 4) && p[2] == 240);
            else if (x + i < WIDTH)
                CHECK(memcmp(p, texture.rgb[y][x + i], CHANNELS) == 0);
        }
    }
    CHECK(overlap == (i == 3 ? 128 : i == 2 || i == 4 ? 64 : 0));
}

int main(void)
{
    test_seeking();
    for (int i = 0; i <= LAST_FRAME; ++i) {
        if (i % 2)
            test_motion(i);
        test_appearance(i);
        test_layers(i);
    }
    return EXIT_SUCCESS;
}
