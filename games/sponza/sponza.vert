#version 450
// Only previous clip X, Y and W are needed for reprojection.
layout(push_constant) uniform Camera {
    mat4 vp;
    vec4 prevX, prevY, prevW;
    vec4 sampleExtent;
};
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 texcoord;
layout(location=0) out vec3 world;
layout(location=1) out vec3 surface;
layout(location=2) out vec3 uv;
layout(location=3) out vec3 previous;
layout(location=4) flat out vec4 offsets;
void main() {
    vec4 pos = vec4(position, 1);
    gl_Position = vp * pos;
    // Positive Vulkan viewport height. FSR treats sample centers as pixel - jitter.
    gl_Position.xy += 2.0*sampleExtent.xy/sampleExtent.zw*gl_Position.w;
    previous = vec3(dot(prevX,pos),dot(prevY,pos),dot(prevW,pos));
    offsets = sampleExtent;
    world = position;
    surface = normal;
    uv = texcoord;
}
