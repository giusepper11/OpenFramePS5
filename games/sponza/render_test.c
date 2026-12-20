/* Overlapping synthetic red and blue triangles exercise depth, layers and BGRA. */
#include "render.h"
#include <stdio.h>
#include <math.h>

#ifdef SP_RENDER_TEST
const float *sp_read_inputs(sp_renderer *, unsigned, unsigned);
#endif

int main(void)
{
    const char *error;
    float v[]={
        -1,-1,.2f, 0,1,0, 0,0,1,
         1,-1,.2f, 0,1,0, 0,0,1,
         0, 1,.2f, 0,1,0, 0,0,1,
        -1,-1,.8f, 0,1,0, 0,0,0,
         1,-1,.8f, 0,1,0, 0,0,0,
         0, 1,.8f, 0,1,0, 0,0,0};
    uint32_t indices[]={0,1,2,3,4,5};
    unsigned char pixels[]={0,0,255,255,255,0,0,255};
    sp_scene scene={.vertex_count=6,.index_count=6,.layers=2,.side=1,
        .vertices=v,.indices=indices,.pixels=pixels,
        .cameras={{0,0,2.85f,0,0,-1,1,0},{0,0,3.85f,0,0,-1,1,0}}};
    if (sp_create(&scene,0,32,&error) || !error) return 1;
    sp_renderer *r=sp_create(&scene,32,32,&error);
    if (!r) { puts(error); return 1; }
    float vp[]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const uint32_t *p=sp_draw(r,vp,&error);
    int ok=p && (p[16*32+16]&0xff00ffffu)==0xff000000u && (p[16*32+16]&0xff0000u);
#ifdef SP_RENDER_TEST
    sp_inputs images;
    /* GPU-only draw must not overwrite the previous SDR readback. */
    float flipped[]={1,0,0,0,0,1,0,0,0,0,-1,0,0,0,1,1};
    if (!p || !sp_draw_gpu(r,flipped,flipped,0,0,&images,&error)) return 1;
    ok=ok && images.color && images.depth && images.motion && (p[16*32+16]&0xff0000u);
    const float *blue=sp_read_inputs(r,16,16);
    ok=ok && blue && blue[0]==0 && blue[2]>0;
    if (sp_draw_gpu(r,vp,vp,0,0,NULL,&error) || !error) ok=0;
    /* The left edge at row 16 crosses x=8.25 before jitter. FSR maps
     * a sample center back to center - jitter. Check actual coverage,
     * since a reversed projection can still give zero camera velocity. */
    const float offsets[][2]={{.375f,0},{-.375f,0},{.25f,.375f},{.25f,-.375f}};
    const float depths[]={1,.2f,.2f,1};
    for (unsigned i=0;i<4;i++) {
        p=sp_draw_inputs(r,vp,vp,offsets[i][0],offsets[i][1],&images,&error);
        const float *edge=sp_read_inputs(r,8,16);
        if (!p || !edge || fabsf(edge[4]-depths[i])>.0001f) {
            fprintf(stderr,"Jitter case %u expected depth %.1f, got %.1f\n",
                    i,depths[i],edge?edge[4]:-1.f);
            ok=0;
        }
    }
    float prev[]={1,0,0,0,0,1,0,0,0,0,1,0,.25f,-.125f,0,1};
    p=sp_draw_inputs(r,vp,prev,.375f,-.25f,&images,&error);
    ok=ok && p && images.color && images.depth && images.motion && images.reactive &&
        images.composition && images.front && images.background && images.layer;
    const float *a=sp_read_inputs(r,16,16);
    ok=ok && a && a[0]>0 && a[1]==0 && a[2]==0 && a[3]==1 &&
        fabsf(a[4]-.2f)<.0001f && fabsf(a[8]-4)<.001f && fabsf(a[9]+2)<.001f;
    a=sp_read_inputs(r,1,30);
    ok=ok && a && a[4]==1 && a[8]==0 && a[9]==0 && a[12]==0 && a[16]==0 && a[27]==0;
    p=sp_draw_inputs(r,vp,vp,-.5f,.5f,&images,&error);
    a=sp_read_inputs(r,16,16);
    ok=ok && p && a && fabsf(a[8])<.001f && fabsf(a[9])<.001f;
    if (sp_draw_inputs(r,vp,vp,1,0,&images,&error) || !error || images.color) ok=0;
    ok=ok && !sp_resize(r,33,32) && !sp_resize(r,0,32) && sp_resize(r,16,16);
    p=sp_draw_inputs(r,vp,prev,-.5f,.125f,&images,&error);
    a=sp_read_inputs(r,8,8);
    ok=ok && p && a && fabsf(a[8]-2)<.001f && fabsf(a[9]+1)<.001f;
    prev[15]=0;
    p=sp_draw_inputs(r,vp,prev,0,0,&images,&error);
    a=sp_read_inputs(r,8,8);
    ok=ok && p && a && a[8]==0 && a[9]==0 && sp_resize(r,32,32);
    /* At this orthographic scale the near rotor is in front of the triangle
     * while the farther rotor is occluded. Both move with a fixed camera. */
    float ortho[]={1,0,0,0,0,-1,0,0,0,0,-.1f,0,0,0,.2f,1};
    float pane[]={1,0,0,0,0,-1,0,0,0,0,-.1f,0,-.049f,.064f,.2f,1};
    p=sp_draw_inputs(r,pane,pane,0,0,&images,&error);
    a=sp_read_inputs(r,14,15);
    if (!p || !a || a[0]!=0 || a[2]<=0) return 1;
    float background=a[2];
    sp_objects(r,1,0,0,-1.f/30);
    p=sp_draw_inputs(r,pane,pane,0,0,&images,&error);
    /* A pane transmits 40% of the blue triangle while moving left in
     * reprojection. Linear blending must leave the output opaque. */
    a=sp_read_inputs(r,14,15);
    if (sp_glass(r)) {
        ok=ok && p && a && fabsf(a[0]-.025f*.6f)<.001f && fabsf(a[1]-.58f*.6f)<.001f &&
            a[12]==.6f && a[16]==.6f && a[27]==.6f && fabsf(a[26]-.12f)<.001f && fabsf(a[24])<.001f &&
            fabsf(a[2]-(.93f*.6f+background*.4f))<.001f && a[3]==1 && a[4]<.12f && a[8]<-.3f;
    } else {
        ok=ok && p && a && a[2]==background && fabsf(a[4]-.12f)<.001f;
    }
    p=sp_draw_inputs(r,ortho,ortho,0,0,&images,&error);
    a=sp_read_inputs(r,14,15);
    ok=ok && p && a && a[2]>a[0] && a[4]<.2f && a[8]<-.3f && a[12]==.2f && a[16]==0 && a[27]==1;
    a=sp_read_inputs(r,18,17);
    ok=ok && a && a[0]==0 && fabsf(a[4]-.12f)<.001f && fabsf(a[8])<.001f;
    sp_objects(r,1,1,0,-1.f/30);
    p=sp_draw_inputs(r,ortho,ortho,0,0,&images,&error);
    a=sp_read_inputs(r,18,17);
    ok=ok && p && a && a[0]>a[2] && a[4]<.2f && a[8]>.7f && a[27]==0 && a[24]==a[8];
    sp_objects(r,1,0,0,0);
    p=sp_draw_inputs(r,ortho,ortho,.25f,-.1f,&images,&error);
    a=sp_read_inputs(r,14,15);
    ok=ok && p && a && fabsf(a[8])<.001f && fabsf(a[9])<.001f;
    sp_objects(r,0,0,0,0);
#endif
    vp[10]=-1;
    vp[14]=1;
    p=sp_draw(r,vp,&error);
    ok=ok && p && (p[16*32+16]&0xffffff00u)==0xff000000u && (p[16*32+16]&255u);
    if (error) puts(error);
    sp_destroy(r);
    puts(ok?"depth and layers passed":"render failed");
    return !ok;
}
