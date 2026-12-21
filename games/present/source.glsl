// The independent Vulkan producer exports linear BGRA8 to the viewer.
layout(local_size_x=8,local_size_y=8) in;
layout(std430,binding=0) writeonly buffer Target { uint pixels[]; };
layout(std430,binding=1) readonly buffer Clock { uint frame; };
#include "tile.glsl"

vec3 scene(vec2 uv,float t);

void main()
{
    uvec2 p=gl_GlobalInvocationID.xy;
#ifdef LAB_LINEAR_SOURCE
    if (p.y>=1080u) return;
    uint offset=p.y*1920u+p.x;
#else
    uint offset=tile(p.x,p.y);
    if (p.y>=1080u) { pixels[offset]=0u; return; }
#endif
    vec2 uv=(vec2(p)+0.5-vec2(960,540))/540.;
    vec3 color=scene(vec2(uv.x,-uv.y),float(frame)*6.2831853/120.);
    color*=1.-.10*dot(uv,uv);
    if (p.y<146u || p.y>=976u) color=mix(vec3(.018,.04,.085),color,.15);
    uint value=packUnorm4x8(vec4(color.bgr,1.));
    // The three corner samples are exact and have different parity on each endpoint.
    if ((p.x==0u && p.y==0u) || (p.x==1919u && p.y==1079u) || (p.x==960u && p.y==0u))
#ifdef LAB_LINEAR_SOURCE
        value=0xff000000u | (SCENE_ID<<16) | frame;
#else
        value=0xff000000u | (SCENE_ID<<16) | ((frame&1u)*0xff00u) | (frame*2u);
#endif
    pixels[offset]=value;
}
