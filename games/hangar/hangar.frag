#version 460
#extension GL_EXT_ray_query : require
#extension GL_GOOGLE_include_directive : require
#include "../../src/radv/masks.glsl"
#ifdef LAB_SCENE68
#include "../present/scene68.glsl"
#endif
layout(early_fragment_tests) in;
layout(set=0,binding=0) uniform sampler2DArray maps[3];
layout(push_constant) uniform Camera {
    mat4 vp;
    vec4 prevX, prevY, prevW;
    vec4 sampleExtent;
};
layout(location=0) in vec3 world;
layout(location=1) in vec3 surface;
layout(location=2) in vec3 uv;
layout(location=3) in vec3 previous;
layout(location=4) flat in vec4 offsets;
layout(location=0) out vec4 color;
layout(location=1) out vec4 linearColor;
layout(location=2) out float deviceDepth;
layout(location=3) out vec2 velocity;
layout(location=4) out float reactive;
layout(location=5) out float composition;
layout(location=6) out vec4 background;
layout(location=7) out vec4 layer;
// Reconstruct a tangent frame from the transformed triangle, including mirrored UVs.
vec3 mappedNormal(vec3 n, vec3 encoded) {
    vec3 dx=dFdx(world), dy=dFdy(world);
    vec2 a=dFdx(uv.xy), b=dFdy(uv.xy);
    vec3 t=dx*b.y-dy*a.y;
    t-=n*dot(t,n);
    float det=a.x*b.y-a.y*b.x;
    if (abs(det)<1e-12 || dot(t,t)<1e-18) return n;
    t=normalize(t)*sign(det);
    vec3 binormal=cross(n,t)*sign(det*dot(n,cross(dx,dy)));
    return normalize(mat3(t,binormal,n)*(2.0*encoded-1.0));
}

layout(std430,binding=2) readonly buffer Scene {
    vec4 eyeMode;
    vec4 rows[];
};

layout(binding=1) uniform accelerationStructureEXT scene;
layout(std430,binding=3) readonly buffer Vertices { float vertices[]; };
layout(std430,binding=4) readonly buffer Indices { uint indices[]; };

vec3 attr(uint index) {
    uint offset=9*indices[index]+6;
    return vec3(vertices[offset],vertices[offset+1],vertices[offset+2]);
}

vec3 reflected(vec3 origin,vec3 dir,float rough) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q,scene,gl_RayFlagsOpaqueEXT,255,origin,0.025,dir,180.0);
    while (rayQueryProceedEXT(q)) {}
    if (rayQueryGetIntersectionTypeEXT(q,true)==gl_RayQueryCommittedIntersectionNoneEXT)
        return vec3(.20,.37,.58);
    uint i=rayQueryGetIntersectionInstanceCustomIndexEXT(q,true)
          +3*rayQueryGetIntersectionPrimitiveIndexEXT(q,true);
    vec2 bc=rayQueryGetIntersectionBarycentricsEXT(q,true);
    vec3 hit=attr(i)*(1-bc.x-bc.y)+attr(i+1)*bc.x+attr(i+2)*bc.y;
    return textureLod(maps[0],hit,1+4*rough).rgb*1.7;
}

void main() {
    vec3 n = normalize(surface);
    vec2 current = gl_FragCoord.xy - offsets.xy;
    deviceDepth = gl_FragCoord.z;
    // Remove the projection jitter before measuring previous minus current.
    // Clamp invalid reprojections near the eye plane to one viewport.
    vec2 delta=previous.xy*(0.5*offsets.zw/max(previous.z,0.00001))+(0.5*offsets.zw-current);
    velocity = previous.z > 0.00001 ? clamp(delta,-offsets.zw,offsets.zw) : vec2(0.0);
    layer=vec4(velocity,deviceDepth,0);
    vec3 base=texture(maps[0],uv).rgb;
    vec2 rm=texture(maps[2],uv).gb;
    vec3 v=normalize(eyeMode.xyz-world);
    if (dot(n,v)<0) n=-n;
    vec3 origin=world+n*.035;
    vec3 smoothN=n;
    n=mappedNormal(n,texture(maps[1],uv).rgb);
    int mode=int(eyeMode.w);
    vec3 lamp=vec3(0,32,68)-world;
    vec3 l=normalize(lamp);
    float nl=max(dot(n,l),0);
    float intensity=6/(1+dot(lamp,lamp)*.00045);
    if ((mode&1)!=0 && nl>0) {
        rayQueryEXT q;
        rayQueryInitializeEXT(q,scene,gl_RayFlagsTerminateOnFirstHitEXT|gl_RayFlagsOpaqueEXT,
            255,origin,.025,l,length(lamp));
        while (rayQueryProceedEXT(q)) {}
        if (rayQueryGetIntersectionTypeEXT(q,true)!=gl_RayQueryCommittedIntersectionNoneEXT)
            intensity=0;
    }
    float gloss=pow(max(dot(n,normalize(l+v)),0),mix(120,5,rm.x));
    vec3 f0=mix(vec3(.04),base,rm.y);
    vec3 light=base*vec3(.44,.58,.77)+intensity*vec3(1,.82,.63)*nl*
        (base*(1-.65*rm.y)+gloss*f0*2);
    reactive=0;
    composition=0;
    if ((mode&2)!=0 && (rm.y>.35 || rm.x<.55 || smoothN.y>.84)) {
        float fresnel=pow(clamp(1-dot(n,v),0,1),5);
        float weight=(.22+.52*fresnel)*(1-.65*rm.x);
        light+=reflected(origin,reflect(-v,normalize(mix(smoothN,n,.09))),rm.x)*weight;
        reactive=weight;
    }
#ifdef LAB_SCENE68
    color=vec4(scene68(light),1);
#else
    color=vec4(light/(1+.7*light),1);
#endif
    linearColor=color;
    background=vec4(color.rgb,0);
}
