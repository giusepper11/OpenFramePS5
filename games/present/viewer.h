#ifndef PRESENT_VIEWER_H
#define PRESENT_VIEWER_H
#include <openframe/fsr31.h>
int viewer_open(of_fsr_radv_device *device);
#ifdef LAB_LIVE41
struct final_surface;
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,const struct final_surface *dst);
#else
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,VkBuffer destination,VkDeviceSize bytes);
#endif
void viewer_close(void);
#endif
