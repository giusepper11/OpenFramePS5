/* Offscreen visual check using the same cameras and shaders as the console. */
#include "render.h"
#include "camera.h"
#include "compare.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    sp_scene scene;
    if (argc != 2 || !sp_load(&scene,argv[1])) return 1;
    const char *err = NULL;
    sp_renderer *r = sp_create(&scene,SP_W,SP_H,&err);
    int ok = r != NULL;
    for (unsigned i=0; ok && i<6; ++i) {
        sp_camera c = {0};
        float m[16];
        sp_pose(&c,scene.cameras,(i+2)%6);
        sp_matrix(&c,m);
        const uint32_t *pixels = sp_draw(r,m,&err);
        if (!pixels) { ok=0; break; }
        char name[40];
        snprintf(name,sizeof name,"camera%u.ppm",c.pose+1);
        FILE *f = fopen(name,"wb");
        if (!f) { ok=0; break; }
        fprintf(f,"P6\n%d %d\n255\n",SP_W,SP_H);
        for (unsigned j=0;j<SP_W*SP_H;j++) {
            putc((pixels[j]>>16)&255,f);
            putc((pixels[j]>>8)&255,f);
            putc(pixels[j]&255,f);
        }
        ok = !ferror(f);
        if (fclose(f)) ok=0;
    }
    if (r) sp_destroy(r);
    sp_free(&scene);
    if (!ok) fprintf(stderr,"%s\n",err ? err : "Preview failed");
    return !ok;
}
