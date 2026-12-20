#include "camera.h"
#include <math.h>
#include <string.h>

void sp_pose(sp_camera *c, float poses[6][8], unsigned pose)
{
    c->pose = pose % 6;
    float *p = poses[c->pose];
    memcpy(c->eye,p,sizeof c->eye);
    c->yaw = atan2f(p[3],-p[5]);
    c->pitch = atan2f(p[4],sqrtf(p[3]*p[3]+p[5]*p[5]));
    c->fov = p[6];
    c->elapsed = 0;
}

static float axis(int x)
{
    x -= 128;
    return x < -20 ? (x+20)/108.f : x > 20 ? (x-20)/107.f : 0;
}

void sp_step(sp_camera *c, float poses[6][8], sp_input input, float dt)
{
    unsigned press = input.buttons & ~c->previous;
    c->previous = input.buttons;
    if (c->locked) return;
    if (dt > .2f) dt = .2f;
    if (press & 0xc00) {
        sp_pose(c,poses,c->pose + ((press & 0x800) ? 1 : 5));
        c->tour = 0;
    }
    if (press & 0x4000) {
        c->tour = !c->tour;
        if (c->tour) sp_pose(c,poses,c->pose);
    }
    float x = axis(input.lx), z = -axis(input.ly);
    float turn = axis(input.rx), tilt = -axis(input.ry);
    float lift = ((int)input.r2-input.l2)/255.f;
    if (x || z || turn || tilt || fabsf(lift) > .08f) c->tour = 0;
    if (c->tour) {
        c->elapsed += dt;
        if (c->elapsed >= 8) sp_pose(c,poses,c->pose+1);
        float *p = poses[c->pose];
        float t = c->elapsed * .78539816f;
        c->yaw = atan2f(p[3],-p[5]) + .16f*sinf(t);
        for (int i=0;i<3;i++) c->eye[i] = p[i] + .35f*(1-cosf(t))*p[3+i];
        return;
    }
    c->yaw += 1.65f*turn*dt;
    c->pitch += 1.4f*tilt*dt;
    if (c->pitch > 1.5f) c->pitch = 1.5f;
    if (c->pitch < -1.5f) c->pitch = -1.5f;
    float s = sinf(c->yaw), k = cosf(c->yaw);
    c->eye[0] += 3*dt*(x*k+z*s);
    c->eye[2] += 3*dt*(x*s-z*k);
    if (fabsf(lift) > .08f) c->eye[1] += 2*dt*lift;
}

/* Right-handed glTF world to Vulkan clip coordinates, positive viewport height. */
void sp_matrix(const sp_camera *c, float m[16])
{
    float s = sinf(c->yaw), k = cosf(c->yaw);
    float v = sinf(c->pitch), h = cosf(c->pitch), scale = 1/tanf(.5f*c->fov);
    float right[] = {k,0,s}, up[] = {-s*v,h,k*v}, front[] = {s*h,v,-k*h};
    const float near = .05f, far = SP_FAR, a = far/(far-near);
    for (int i=0;i<3;i++) {
        m[i*4] = right[i]*scale*(9.f/16);
        m[i*4+1] = -up[i]*scale;
        m[i*4+2] = a*front[i];
        m[i*4+3] = front[i];
    }
    for (int j=0;j<4;j++)
        m[12+j] = -m[j]*c->eye[0]-m[j+4]*c->eye[1]-m[j+8]*c->eye[2];
    m[14] -= near*a;
}
