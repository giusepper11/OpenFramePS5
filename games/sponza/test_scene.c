/* Synthetic OPS1 inputs, plus an optional real pack. Run in a scratch directory. */
#include "scene.h"

#include <stdio.h>

static int fixture(unsigned fault)
{
    uint32_t h[] = {0x3153504f, 2, 3, 3, 1, 1024, 6, 11};
    float camera[] = {0, 0, 0, 0, 0, -1, 1, 0};
    float vertices[27] = {0};
    uint32_t indices[] = {0, 1, 2};
    enum { MAP_SIZE = 1398128, BYTES = 3*MAP_SIZE };
    static unsigned char pixel[BYTES+1] = {40, 80, 120, 255};
    pixel[BYTES-1] = 37;
    FILE *f = fopen("scene-test.bin", "wb");
    if (!f) return 0;
    if (fault == 1) h[0] = 0;
    if (fault == 2) h[2] = UINT32_MAX;
    if (fault == 3) camera[5] = 0;
    if (fault == 4) vertices[8] = 1;
    if (fault == 5) indices[2] = 3;
    if (fault == 8) h[1] = 1;
    if (fault == 9) h[7] = 10;
    if (fault == 10) h[5] = 2048;
    fwrite(h, sizeof h, 1, f);
    for (int i = 0; i < 6; ++i) fwrite(camera, sizeof camera, 1, f);
    fwrite(vertices, sizeof vertices, 1, f);
    fwrite(indices, sizeof indices, 1, f);
    fwrite(pixel, 1, fault == 6 ? BYTES-1 : fault == 7 ? BYTES+1 : BYTES, f);
    if (fclose(f)) return 0;
    sp_scene s;
    int loaded = sp_load(&s, "scene-test.bin");
    int ok = fault ? !loaded && !s.vertices && !s.indices && !s.pixels
                   : loaded && s.vertex_count == 3 && s.pixels[1] == 80 &&
                     s.pixels[BYTES-1] == 37 && s.levels == 11 && s.side == 1024;
    sp_free(&s);
    return ok && !remove("scene-test.bin");
}

int main(int argc, char **argv)
{
    sp_scene missing;
    FILE *existing = fopen("scene-test.bin", "rb");
    if (existing) {
        fclose(existing);
        fputs("Use a scratch directory without scene-test.bin\n", stderr);
        return 1;
    }
    if (sp_load(&missing, "scene-test.bin")) return 1;
    for (unsigned i = 0; i <= 10; ++i)
        if (!fixture(i)) { fprintf(stderr, "Failed fixture %u\n", i); return 1; }
    if (argc == 2) {
        sp_scene s;
        if (!sp_load(&s, argv[1])) return 2;
        printf("%u vertices, %u indices, %u layers\n", s.vertex_count, s.index_count, s.layers);
        sp_free(&s);
    }
    return 0;
}
