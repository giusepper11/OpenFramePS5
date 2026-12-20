#include "camera.h"
#include <assert.h>
#include <math.h>

int main(void)
{
    float poses[6][8] = {{0}}, m[16];
    for (int i=0;i<6;i++) {
        poses[i][0]=(float)i;
        poses[i][5]=-1;
        poses[i][6]=1;
    }
    sp_camera c={.tour=1};
    sp_input in={0,128,128,128,128,0,0};
    sp_pose(&c,poses,2);
    sp_matrix(&c,m);
    assert(fabsf(2*m[0]+m[12])<.001f && m[5]<0);
    assert(m[11]==-1 && -m[10]+m[14]>0 && -m[10]+m[14]<1);
    for (int i=0;i<6;i++) {
        unsigned pose=c.pose;
        for (int j=0;j<64;j++) sp_step(&c,poses,in,.125f);
        assert(c.tour && c.pose==(pose+1)%6);
    }
    in.lx=144;
    sp_step(&c,poses,in,.1f);
    assert(c.tour);
    in.lx=255;
    sp_step(&c,poses,in,.1f);
    assert(!c.tour && c.eye[0]>2);
    in.lx=128;
    in.buttons=0x400;
    sp_step(&c,poses,in,.1f);
    sp_step(&c,poses,in,.1f);
    assert(c.pose==1);
    in.buttons=0x4000;
    sp_step(&c,poses,in,.1f);
    assert(c.tour);
    float locked[16];
    sp_matrix(&c,locked);
    c.locked=1;
    in.lx=255; in.rx=10; in.r2=255; in.buttons=0x800;
    for (int i=0;i<90;i++) sp_step(&c,poses,in,.125f);
    sp_matrix(&c,m);
    for (int j=0;j<16;j++) assert(m[j]==locked[j]);
    c.locked=0;
    sp_step(&c,poses,in,.1f);
    assert(!c.tour && c.pose==1);
    return 0;
}
