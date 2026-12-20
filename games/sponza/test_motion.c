#include "motion.h"
#include <assert.h>
#include <math.h>

int main(void)
{
    float poses[6][8]={0};
    const float rates[]={0,.15f,-.6f,0,0,1.2f};
    sp_camera a,b,m;
    assert(!sp_motion_pose(&m,poses,401,63));
    assert(sp_motion_seconds(63)==0.f);
    assert(sp_motion_seconds(62)==-sp_motion_seconds(64));
    for (unsigned step=2;step<=64;step+=2)
        assert(fabsf(sp_motion_seconds(step)-sp_motion_seconds(step-2)-1.f/30)<.000001f);
    assert(!sp_motion_pose(&m,poses,810,63) && !sp_motion_pose(&m,poses,817,63));
    assert(!sp_motion_pose(&m,poses,811,65));
    for (unsigned i=0;i<6;i++) {
        poses[i][0]=(float)i;
        poses[i][5]=-1;
        poses[i][6]=1.1f;
        assert(sp_motion_pose(&a,poses,811+i,62));
        assert(sp_motion_pose(&m,poses,811+i,63));
        assert(sp_motion_pose(&b,poses,811+i,64));
        assert(m.pose==i && m.fov==1.1f && m.yaw==0 && m.pitch==0);
        assert(a.fov==m.fov && b.fov==m.fov);
        assert(fabsf(30*(b.yaw-a.yaw)-rates[i])<.0001f);
        assert(a.yaw+b.yaw==0);
        for (unsigned j=0;j<3;j++) {
            float speed=i==3 && j==2 ? -1.5f : i==4 && j==0 ? 1.f : 0.f;
            assert(fabsf(30*(b.eye[j]-a.eye[j])-speed)<.0001f);
            assert(m.eye[j]==poses[i][j]);
            assert(fabsf((a.eye[j]+b.eye[j])*.5f-m.eye[j])<.0001f);
        }
    }
    return 0;
}
