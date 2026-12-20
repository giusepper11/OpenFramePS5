#include "camera.h"
#include "render.h"
#include <stdio.h>

int main(int argc,char **argv)
{
    sp_scene s;
    const char *error=NULL;
    if (argc!=2 || !sp_load(&s,argv[1])) return 1;
    sp_renderer *r=sp_create(&s,640,360,&error);
    if (!r) { fprintf(stderr,"%s\n",error); return 2; }
    sp_camera c={0};
    float vp[16];
    for (unsigned i=0;i<8;i++) {
        sp_pose(&c,s.cameras,i<4?0:i-3);
        sp_matrix(&c,vp);
        hg_frame(r,c.eye,i<4?i:3,90,89);
        const uint32_t *data=sp_draw(r,vp,&error);
        if (!data) { fprintf(stderr,"%s\n",error); return 3; }
        if (fwrite(data,4,640*360,stdout)!=640*360) return 4;
    }
    sp_destroy(r);
    sp_free(&s);
    return 0;
}
