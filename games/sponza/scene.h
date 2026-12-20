#ifndef SP_SCENE_H
#define SP_SCENE_H

#include <stdint.h>

typedef struct sp_scene {
    uint32_t vertex_count, index_count, layers, side;
    #ifdef SP_HANGAR
    unsigned groups, frames, counts[64];
    float *tracks;
#endif
    float cameras[6][8]; /* Eye xyz, unit direction xyz, vertical FOV (radians), zero. */
    float *vertices; /* World xyz, unit normal xyz, UV, texture layer. */
    uint32_t *indices;
    /* BC7 arrays in order: sRGB color, linear XYZ normal, linear material
     * (G roughness, B metallic). Each mip holds all layers, largest first. */
    unsigned char *pixels;
    uint32_t levels; /* 11 for OPS1 revision 2, zero for synthetic RGBA8. */
} sp_scene;

/* Pass an empty destination. Failure leaves it zeroed. */
int sp_load(sp_scene *scene, const char *path);
void sp_free(sp_scene *scene);

#endif
