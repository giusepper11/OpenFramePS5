/* One in-flight source. Only a completed fence publishes the slot to AGC. */
#include "viewer.h"
extern uint64_t viewer_bytes(int);
static of_fsr_radv_device dev68;
static unsigned peak68[2];
static VkQueue queue69;
static VkFence fence69;
static PFN_vkQueueSubmit submit69;
static PFN_vkResetFences reset69;
static PFN_vkWaitForFences wait69;
static PFN_vkGetFenceStatus status69;
static PFN_vkDestroyFence destroy69;
static unsigned pending69, frame69, early69;
static uint64_t started69, source_us69, wait_us69;

void *endpoint69(unsigned slot)
{
    if (!sources.ptr || slot>1) return NULL;
    return (char *)sources.ptr+slot*(sources.bytes/2);
}

static int attach68(void)
{
    PFN_vkGetDeviceQueue queue;
    PFN_vkCreateFence create;
#define GET69(dst,name) do { dst=(PFN_vk##name)dev68.resolve(dev68.instance,"vk" #name); if (!dst) return 0; } while (0)
    GET69(queue,GetDeviceQueue);
    GET69(submit69,QueueSubmit);
    GET69(create,CreateFence);
    GET69(destroy69,DestroyFence);
    GET69(reset69,ResetFences);
    GET69(wait69,WaitForFences);
    GET69(status69,GetFenceStatus);
#undef GET69
    queue(dev68.device,dev68.family,0,&queue69);
    VkFenceCreateInfo info={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    return create(dev68.device,&info,NULL,&fence69)==VK_SUCCESS;
}

int launch69(unsigned id)
{
    if (pending69 || unsafe_gpu || id>LAB_PAIRS || (id && ready[(id-1)%2]!=id-1))
        return __LINE__;
    started69=sceKernelGetProcessTime();
    VkCommandBuffer cmd=viewer_frame(ORBIT,id,VK_NULL_HANDLE,0);
    if (!cmd || reset69(dev68.device,1,&fence69)) return __LINE__;
    VkSubmitInfo info={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    ready[id%2]=UINT64_MAX;
    frame69=id;
    pending69=1;
    if (submit69(queue69,1,&info,fence69)) {
        unsafe_gpu=1;
        return -__LINE__;
    }
    return 0;
}

void poll69(void)
{
    if (pending69==1 && status69(dev68.device,fence69)==VK_SUCCESS) {
        source_us69+=sceKernelGetProcessTime()-started69;
        ++early69;
        pending69=2;
    }
}

static int source68(unsigned scene,unsigned id)
{
    if (scene!=ORBIT) return __LINE__;
    if (!id) {
        int rc=launch69(0);
        if (rc) return rc;
    }
    if (!pending69 || frame69!=id) return __LINE__;
    uint64_t begin=sceKernelGetProcessTime();
    if (wait69(dev68.device,1,&fence69,VK_TRUE,5000000000ull)) {
        unsafe_gpu=1;
        return -__LINE__;
    }
    uint64_t end=sceKernelGetProcessTime();
    if (id) {
        wait_us69+=end-begin;
        if (pending69==1) source_us69+=end-started69;
    }
    pending69=0;
    return 0;
}

static void close68(void)
{
    if (pending69 && wait69(dev68.device,1,&fence69,VK_TRUE,5000000000ull)) {
        unsafe_gpu=1;
        return;
    }
    if (fence69) destroy69(dev68.device,fence69,NULL);
    viewer_close();
}
