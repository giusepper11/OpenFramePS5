/* Synthetic producer queue. No driver, GPU or console required. */
#include "lab.h"
#include <assert.h>
#include <stdio.h>
static unsigned char memory[128];
static struct { void *ptr; size_t bytes; } sources={memory,sizeof memory};
static int unsafe_gpu;
static uint64_t ready[2]={UINT64_MAX,UINT64_MAX};
static uint64_t now;
static uint64_t sceKernelGetProcessTime(void) { return ++now; }
#include "scene69.inc"

static unsigned fail, submitted, waited, closed;
VkCommandBuffer viewer_frame(unsigned scene,unsigned id,VkBuffer dst,VkDeviceSize bytes)
{
    assert(scene==ORBIT && id<=LAB_PAIRS && !dst && !bytes);
    return fail==1?VK_NULL_HANDLE:(VkCommandBuffer)(uintptr_t)1;
}
void viewer_close(void) { ++closed; }
static VkResult VKAPI_CALL reset(VkDevice d,uint32_t n,const VkFence *f)
{
    assert(d==dev68.device && n==1 && *f==fence69);
    return VK_SUCCESS;
}
static VkResult VKAPI_CALL send_frame(VkQueue q,uint32_t n,const VkSubmitInfo *info,VkFence f)
{
    assert(q==queue69 && n==1 && f==fence69 && info->commandBufferCount==1);
    ++submitted;
    return fail==2?VK_ERROR_DEVICE_LOST:VK_SUCCESS;
}
static VkResult VKAPI_CALL status(VkDevice d,VkFence f)
{
    assert(d==dev68.device && f==fence69);
    return fail==3?VK_NOT_READY:VK_SUCCESS;
}
static VkResult VKAPI_CALL wait_frame(VkDevice d,uint32_t n,const VkFence *f,VkBool32 all,uint64_t timeout)
{
    assert(d==dev68.device && n==1 && *f==fence69 && all && timeout==5000000000ull);
    ++waited;
    return fail==4?VK_TIMEOUT:VK_SUCCESS;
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
    reset69=reset;
    submit69=send_frame;
    wait69=wait_frame;
    status69=status;
    assert(endpoint69(0)==memory && endpoint69(1)==memory+64 && !endpoint69(2));
    assert(launch69(1)>0 && !submitted);
    assert(!source68(ORBIT,0));
    ready[0]=0;
    for (unsigned i=1;i<=LAB_PAIRS;i++) {
        fail=i%2?3:0;
        assert(!launch69(i) && ready[i%2]==UINT64_MAX);
        assert(launch69(i)>0 && source68(ORBIT,i+1)>0);
        poll69();
        poll69();
        assert(ready[i%2]==UINT64_MAX && !source68(ORBIT,i));
        ready[i%2]=i;
    }
    assert(early69==60 && submitted==121 && waited==121 && !unsafe_gpu);
    assert(!peak68[0] && !peak68[1]);
    close68();
    assert(closed==1);
    fail=1;
    assert(launch69(0)>0 && !pending69);
    fail=2;
    assert(launch69(0)<0 && unsafe_gpu);
    unsafe_gpu=pending69=0;
    fail=4;
    assert(source68(ORBIT,0)<0 && unsafe_gpu && pending69);
    close68();
    assert(closed==1);
    puts("Lab 69 synthetic fence and alternating targets passed");
    return 0;
}
