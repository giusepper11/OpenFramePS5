#include "scene.h"

#include <stdio.h>
#include <stdlib.h>

void sp_free(sp_scene *s)
{
    if (!s) return;
    #ifdef SP_HANGAR
    free(s->tracks);
#endif
    free(s->vertices);
    free(s->indices);
    free(s->pixels);
    *s = (sp_scene){0};
}

static int valid(const sp_scene *s)
{
    for (unsigned i = 0; i < 6; ++i) {
        const float *p = s->cameras[i];
        float len2 = p[3]*p[3] + p[4]*p[4] + p[5]*p[5];
        for (unsigned j = 0; j < 3; ++j)
            if (!(p[j] >= -1000 && p[j] <= 1000)) return 0;
        if (!(len2 > 0.99f && len2 < 1.01f && p[6] > 0 && p[6] < 3 && p[7] == 0))
            return 0;
    }
    for (uint32_t i = 0; i < s->vertex_count; ++i) {
        const float *v = s->vertices + 9*i;
        for (unsigned j = 0; j < 8; ++j)
            if (!(v[j] >= -65536 && v[j] <= 65536)) return 0;
        if (!(v[8] >= 0 && v[8] < s->layers && (uint32_t)v[8] == v[8])) return 0;
    }
    for (uint32_t i = 0; i < s->index_count; ++i)
        if (s->indices[i] >= s->vertex_count) return 0;
    return 1;
}

int sp_load(sp_scene *s, const char *path)
{
    uint32_t h[8];
    unsigned char extra;
    if (!s) return 0;
    *s = (sp_scene){0};
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return 0;
    /* Little-endian OPS1. Bounds keep the byte counts safe even on 32-bit hosts. */
    if (fread(h, sizeof *h, 8, f) != 8 || h[0] != 0x3153504f || h[1] != 2 ||
        !h[2] || h[2] > 4000000 || !h[3] || h[3] > 18000000 || h[3] % 3 ||
#ifdef SP_HANGAR
        h[4]!=87 || h[5]!=512 || h[6]!=6 || h[7]!=10 ||
#else
        !h[4] || h[4] > 33 || h[5] != 1024 || h[6] != 6 || h[7] != 11 ||
#endif
        fread(s->cameras, sizeof s->cameras, 1, f) != 1)
        goto fail;
    s->vertex_count = h[2];
    s->index_count = h[3];
    s->layers = h[4];
    s->side = h[5];
    s->levels = h[7];
    size_t vb = h[2] * 9 * sizeof(float);
    size_t ib = h[3] * sizeof(uint32_t);
    size_t tb = 0;
    for (unsigned n = 0; n < s->levels; ++n) {
        unsigned blocks = ((s->side >> n) + 3) / 4;
        tb += 3 * s->layers * blocks * blocks * 16;
    }
    s->vertices = malloc(vb);
    s->indices = malloc(ib);
    s->pixels = malloc(tb);
    if (!s->vertices || !s->indices || !s->pixels ||
        fread(s->vertices, 1, vb, f) != vb ||
        fread(s->indices, 1, ib, f) != ib ||
        fread(s->pixels, 1, tb, f) != tb ||
#ifdef SP_HANGAR
        fread(&s->groups,4,1,f)!=1 || !s->groups || s->groups>64 ||
        fread(&s->frames,4,1,f)!=1 || s->frames!=300 ||
        fread(s->counts,4,s->groups,f)!=s->groups ||
        !(s->tracks=malloc(48*s->groups*s->frames)) ||
        fread(s->tracks,48,s->groups*s->frames,f)!=s->groups*s->frames ||
#endif
        fread(&extra, 1, 1, f) != 0 || !valid(s))
        goto fail;
#ifdef SP_HANGAR
    unsigned remaining=s->index_count;
    for (unsigned i=0;i<s->groups;i++) {
        unsigned n=s->counts[i];
        if (!n || n%3 || n>remaining) goto fail;
        remaining-=n;
    }
    if (remaining || s->index_count>=1u<<24) goto fail;
    for (unsigned i=0;i<12*s->groups*s->frames;i++)
        if (!(s->tracks[i]>=-65536 && s->tracks[i]<=65536)) goto fail;
#endif
    fclose(f);
    return 1;
fail:
    fclose(f);
    sp_free(s);
    return 0;
}
