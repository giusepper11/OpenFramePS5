#ifndef SP_CAMERA_H
#define SP_CAMERA_H
#include <stdint.h>
#ifdef SP_HANGAR
#define SP_FAR 650
#else
#define SP_FAR 150
#endif

typedef struct {
    float eye[3], yaw, pitch, fov, elapsed;
    unsigned pose, previous;
    int tour, locked;
} sp_camera;

typedef struct {
    uint32_t buttons;
    uint8_t lx, ly, rx, ry, l2, r2;
} sp_input;

void sp_pose(sp_camera *c, float poses[6][8], unsigned pose);
void sp_step(sp_camera *c, float poses[6][8], sp_input input, float dt);
void sp_matrix(const sp_camera *c, float out[16]);
#endif
