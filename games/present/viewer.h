#ifndef PRESENT_VIEWER_H
#define PRESENT_VIEWER_H
#include <openframe/fsr31.h>
int viewer_open(of_fsr_radv_device *device);
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,VkBuffer destination,VkDeviceSize bytes);
void viewer_close(void);
#endif
