/* Synchronous Vulkan producer. Imported allocations remain caller-owned. */
#include "viewer.h"
#include "import_slot.h"
extern uint64_t viewer_bytes(int);
static of_fsr_radv_device dev68;
static struct radv_context ctx68;
static struct radv_resource slots68[2];
static VkQueue queue68;
static PFN_vkQueueSubmit submit68;
static PFN_vkQueueWaitIdle idle68;
static unsigned peak68[2];

static int attach68(void)
{
    struct radv_context *c=&ctx68;
    c->device=dev68.device;
    PFN_vkGetDeviceQueue queue;
    PFN_vkGetMemoryHostPointerPropertiesEXT query;
    PFN_vkGetPhysicalDeviceMemoryProperties properties;
#define GET68(dst,name) do { dst=(PFN_vk##name)dev68.resolve(dev68.instance,"vk" #name); if (!dst) return 0; } while (0)
    GET68(properties,GetPhysicalDeviceMemoryProperties);
    properties(dev68.physical,&c->memory);
    GET68(queue,GetDeviceQueue);
    queue(c->device,dev68.family,0,&queue68);
    GET68(submit68,QueueSubmit);
    GET68(idle68,QueueWaitIdle);
    GET68(query,GetMemoryHostPointerPropertiesEXT);
    GET68(c->CreateBuffer,CreateBuffer);
    GET68(c->DestroyBuffer,DestroyBuffer);
    GET68(c->GetBufferMemoryRequirements,GetBufferMemoryRequirements);
    GET68(c->AllocateMemory,AllocateMemory);
    GET68(c->FreeMemory,FreeMemory);
    GET68(c->BindBufferMemory,BindBufferMemory);
#undef GET68
    for (unsigned i=0;i<2;i++)
        if (!radv_import_usage(c,&slots68[i],(void *)inputs[i].address,inputs[i].bytes,
                               query,VK_BUFFER_USAGE_TRANSFER_DST_BIT,0)) return 0;
    return 1;
}

static int source68(unsigned scene,unsigned id)
{
    struct radv_resource *dst=slots68+id%2;
    VkCommandBuffer cmd=viewer_frame(scene,id,dst->buffer,dst->size);
    if (!cmd) return __LINE__;
    VkSubmitInfo info={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    if (submit68(queue68,1,&info,VK_NULL_HANDLE) || idle68(queue68)) {
        unsafe_gpu=1;
        return -__LINE__;
    }
    return 0;
}

static void close68(void)
{
    for (unsigned i=0;i<2;i++) {
        if (slots68[i].buffer) ctx68.DestroyBuffer(ctx68.device,slots68[i].buffer,NULL);
        if (slots68[i].memory) ctx68.FreeMemory(ctx68.device,slots68[i].memory,NULL);
    }
    viewer_close();
}
