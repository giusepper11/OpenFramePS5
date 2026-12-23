#include "viewer.h"
#include "lab.h"
#include "../sponza/render.h"
#include "../sponza/camera.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static sp_renderer *renderer;
#ifdef LAB_DISPLAY25
int viewer_extent(unsigned width,unsigned height)
{
    return sp_resize(renderer,width,height);
}
#endif
#ifdef LAB_REFERENCE27
static unsigned tick27;
void viewer_tick27(unsigned tick) { tick27=tick; }
#endif
#ifdef LAB_QUALITY15
static unsigned sample_tick;
void hangar_tick(unsigned tick) { sample_tick=tick; }
#endif
#ifdef LAB_LATENCY10
static unsigned lighting=3;
void viewer_lighting(unsigned profile) { lighting=profile; }
#endif
static float poses[6][8];
#if defined(LAB_BENCH9) || defined(LAB_SCENE68)
extern uint64_t sp_lab_bytes(const sp_renderer *,int);
uint64_t viewer_bytes(int peak) { return renderer?sp_lab_bytes(renderer,peak):0; }
#endif

int viewer_open(of_fsr_radv_device *device)
{
    const char *path="/app0/scene.bin",*error=NULL;
#ifdef LAB_HOST
    path=getenv("LAB_SCENE");
    if (!path) return 0;
#endif
    sp_scene scene={0};
    if (!sp_load(&scene,path)) return 0;
    memcpy(poses,scene.cameras,sizeof poses);
#if defined(LAB_SCENE68) && !defined(LAB_SCENE76)
    renderer=sp_create(&scene,3840,2160,&error);
#else
    renderer=sp_create(&scene,LAB_W,LAB_H,&error);
#endif
    sp_free(&scene);
    if (!renderer || !sp_import_supported(renderer)) {
        fprintf(stderr,"viewer: %s\n",error?error:"host import unavailable");
        return 0;
    }
    return sp_device(renderer,device);
}

#ifdef LAB_LIVE41
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,const struct final_surface *dst)
#else
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,VkBuffer destination,VkDeviceSize bytes)
#endif
{
    /* Replay the same trajectory from scratch for each schedule. */
    sp_camera camera={.tour=1};
    const sp_input neutral={0,128,128,128,128,0,0};
#ifdef SP_HANGAR
    sp_pose(&camera,poses,0);
    unsigned tick=scene*150+id;
#else
    sp_pose(&camera,poses,scene?3:0);
#endif
#ifdef LAB_REFERENCE27
    (void)id;
    camera.elapsed=tick27/360.f;
#elif defined(LAB_QUALITY15)
    tick=sample_tick;
    camera.elapsed=(tick%480)/60.f;
#elif defined(LAB_RENDERER8)
    /* Repeat the smooth eight-second camera orbit without a pose cut. */
    camera.elapsed=(id%240)/30.f;
#else
#ifdef LAB_SCENE76
    extern unsigned half76;
    camera.elapsed=(2*id+half76)/30.f;
#ifdef SP_HANGAR
    tick=2*id+half76;
#endif
#elif defined(LAB_COMPARE72)
    extern unsigned half72;
    camera.elapsed=(id+half72*.5f)/30.f;
#else
    camera.elapsed=id/30.f;
#endif
#endif
    sp_step(&camera,poses,neutral,0);
    float vp[16];
    sp_matrix(&camera,vp);
#ifdef SP_HANGAR
#ifdef LAB_ADAPTIVE11
    unsigned profile=lighting==4?((id/60)%2?1:3):lighting;
    hg_frame(renderer,camera.eye,profile,tick,tick);
#elif defined(LAB_LATENCY10)
    hg_frame(renderer,camera.eye,lighting,tick,tick);
#else
    hg_frame(renderer,camera.eye,3,tick,tick);
#endif
#else
    sp_objects(renderer,1,camera.pose,camera.elapsed,camera.elapsed);
#endif
    const char *error=NULL;
#ifdef LAB_ASYNC69
    if (destination || bytes) return VK_NULL_HANDLE;
    return sp_record_direct(renderer,vp,id%2,&error);
#elif defined(LAB_LIVE41)
    return sp_record_live(renderer,vp,dst,&error);
#else
    return sp_record_final(renderer,vp,destination,bytes,&error);
#endif
}

void viewer_close(void)
{
    if (renderer) sp_destroy(renderer);
    renderer=NULL;
}
