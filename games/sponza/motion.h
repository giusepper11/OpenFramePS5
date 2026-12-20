#ifndef SP_MOTION_H
#define SP_MOTION_H

#include "camera.h"

/* Build 13 sets 811-816 reuse the camera poses and jitter of 401-406.
 * Step 63 is the native reference, also time zero for object motion. */
float sp_motion_seconds(unsigned step);
int sp_motion_pose(sp_camera *camera, float poses[6][8], unsigned set, unsigned step);

#ifndef SP_MOTION_TEST
#include "effects.h"
/* Run outside the timed tour. Reset viewport and history after the run.
 * 1 saved, 2 skipped existing, -1 storage failure, 0 fatal rendering error. */
int sp_motion_run(sp_renderer *r, sp_effects *e, float poses[6][8],
                  unsigned set, const char **error);
#endif
#endif
