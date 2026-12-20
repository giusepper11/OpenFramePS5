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
layout(std430,binding=2) readonly buffer Scene {
    vec4 eyeMode;
    vec4 rows[];
};

mat4x3 model(int i) {
    return transpose(mat3x4(rows[i],rows[i+1],rows[i+2]));
}

void main() {
    int i=6*gl_InstanceIndex;
    mat4x3 m=model(i);
    world=m*vec4(position,1);
    surface=transpose(inverse(mat3(m)))*normal;
    uv=texcoord;
    gl_Position=vp*vec4(world,1);
    gl_Position.xy+=2.0*sampleExtent.xy/sampleExtent.zw*gl_Position.w;
    vec4 old=vec4(model(i+3)*vec4(position,1),1);
    previous=vec3(dot(prevX,old),dot(prevY,old),dot(prevW,old));
    offsets=sampleExtent;
}
