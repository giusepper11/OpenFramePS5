#version 450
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

void main() {
    vec3 n = normalize(surface);
    vec2 current = gl_FragCoord.xy - offsets.xy;
    deviceDepth = gl_FragCoord.z;
    // Remove the projection jitter before measuring previous minus current.
    // Clamp invalid reprojections near the eye plane to one viewport.
    vec2 delta=previous.xy*(0.5*offsets.zw/max(previous.z,0.00001))+(0.5*offsets.zw-current);
    velocity = previous.z > 0.00001 ? clamp(delta,-offsets.zw,offsets.zw) : vec2(0.0);
    layer=vec4(velocity,deviceDepth,0);
    reactive=composition=0;
    if (uv.z < 0) {
        // Indexed rim, dark concentric grooves and a satin metal spindle.
        float r=uv.x;
        vec3 paint=uv.z < -1.5 ? vec3(.96,.36,.015) : vec3(.012,.72,.88);
        if (r < .15) paint=vec3(.65,.72,.81);
        if (r>1.07 && mod(uv.y,4.0)<.5) paint=vec3(.95);
        if (abs(r-.29)<.025 || abs(r-1.02)<.024) paint=vec3(.016,.022,.032);
        float shade=dot(abs(n),vec3(.52,.74,1.0));
        color=uv.z < -2.5 ? vec4(.025,.58,.93,.60) : vec4(paint*shade,1);
#ifdef LAB_SCENE68
        color.rgb=scene68(color.rgb);
#endif
        linearColor=color;
        vec2 hints=ofTemporalMasks(color.a,.2);
        reactive=hints.x;
        composition=hints.y;
        background=vec4(color.rgb,1);
        layer.w=color.a;
        if (uv.z < -1.5 && uv.z >= -2.5) layer.w=0;
        return;
    }
    // Sample one finer level for 2x temporal reconstruction, never for native AA.
    float bias=all(equal(offsets.zw,vec2(1920,1080))) && any(notEqual(offsets.xy,vec2(0))) ? -1.0 : 0.0;
    vec3 base=texture(maps[0],uv,bias).rgb;
    bool material=textureQueryLevels(maps[0])>1;
    vec2 rm=vec2(1,0);
    if (material) {
        rm=texture(maps[2],uv,bias).gb;
        n=mappedNormal(n,texture(maps[1],uv,bias).rgb);
    }

    // Approximate skylight through the atrium and the nearest gallery lamp.
    float sky = 1.0 - smoothstep(1.5, 5.5, abs(world.z));
    vec3 ambient = mix(vec3(0.21,0.16,0.13), vec3(0.55,0.64,0.82), 0.5+0.5*n.y);
    vec3 sun = vec3(1.5,1.32,1.07) * max(dot(n,normalize(vec3(-0.4,1,0.45))),0);
    vec3 lamp = vec3(clamp(round((world.x-2.1)/4.0),-3,2)*4.0+2.1,
                     world.y < 6.7 ? 4.17 : 9.29, world.z < 0 ? -4.77 : 4.77);
    vec3 l = lamp-world;
    float falloff = 1.0/(dot(l,l)+0.18);
    vec3 warm = vec3(2.8,1.32,0.45)*falloff*max(dot(n,l)*sqrt(falloff),0);
    vec3 lit = base*(ambient*(0.6+sky)+sun*sky+warm);
    if (material) {
        // The first, second and fourth VP rows are scaled camera axes.
        mat4 rows=transpose(vp);
        vec3 right=rows[0].xyz, down=rows[1].xyz;
        vec2 ndc=current*2.0/offsets.zw-1.0;
        vec3 view=-normalize(rows[3].xyz+right*ndc.x/dot(right,right)+down*ndc.y/dot(down,down));
        vec3 light=normalize(vec3(-0.4,1,0.45));
        float smoothness=1.0-rm.x;
        float gloss=pow(max(dot(n,normalize(view+light)),0),mix(4,96,smoothness*smoothness));
        vec3 spec=mix(vec3(0.04),base,rm.y);
        lit=lit*(1.0-0.75*rm.y)+spec*(ambient*rm.y+sky*sun*gloss*(0.2+2.0*smoothness));
    }
#ifdef LAB_SCENE68
    color=vec4(scene68(lit),1);
#else
    color = vec4(lit/(1.0+lit*0.65),1);
#endif
    linearColor = color;
    background=vec4(color.rgb,0);
}
