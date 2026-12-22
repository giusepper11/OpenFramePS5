/* Synthetic queue and handles. No driver or console required. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
static struct { uintptr_t address; uint64_t bytes; } inputs[2];
static int unsafe_gpu;
#include "scene68.inc"

static unsigned submitted, waited, fail;
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,VkBuffer dst,VkDeviceSize bytes)
{
    assert(!scene && dst==(VkBuffer)(uintptr_t)(1+id%2) && bytes==67108864);
    return fail==1?VK_NULL_HANDLE:(VkCommandBuffer)(uintptr_t)3;
}
void viewer_close(void) {}

static VkResult VKAPI_CALL send_frame(VkQueue q,uint32_t n,const VkSubmitInfo *info,VkFence f)
{
    assert(q==queue68 && n==1 && !f && info->commandBufferCount==1);
    assert(*info->pCommandBuffers==(VkCommandBuffer)(uintptr_t)3);
    submitted++;
    return fail==2?VK_ERROR_DEVICE_LOST:VK_SUCCESS;
}
static VkResult VKAPI_CALL wait_frame(VkQueue q)
{
    assert(q==queue68);
    waited++;
    return fail==3?VK_ERROR_DEVICE_LOST:VK_SUCCESS;
}

static PFN_vkVoidFunction VKAPI_CALL missing(VkInstance instance,const char *name)
{
    (void)instance;
    (void)name;
    return NULL;
}

int main(void)
{
    dev68.resolve=missing;
    assert(!attach68());
    close68();
    submit68=send_frame;
    idle68=wait_frame;
    for (unsigned i=0;i<2;i++) {
        slots68[i].buffer=(VkBuffer)(uintptr_t)(1+i);
        slots68[i].size=67108864;
    }
    for (unsigned i=0;i<=120;i++) assert(!source68(0,i));
    assert(submitted==121 && waited==121 && !unsafe_gpu);
    fail=1;
    assert(source68(0,1)>0 && submitted==121 && !unsafe_gpu);
    fail=2;
    assert(source68(0,1)<0 && waited==121 && unsafe_gpu);
    unsafe_gpu=0;
    fail=3;
    assert(source68(0,1)<0 && waited==122 && unsafe_gpu);
    assert(!peak68[0] && !peak68[1]);
    puts("Lab 68 synthetic producer ownership passed");
    return 0;
}
