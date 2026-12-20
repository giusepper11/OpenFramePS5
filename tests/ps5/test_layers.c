/* Synthetic Vulkan check. Two uniform layers translate in opposite directions. */
#include "layers.h"
#define OF_SHADERS_ONLY
#include "inventory.h"
#include <stdio.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"check failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    VkApplicationInfo api = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&api};
    VkInstance instance;
    REQUIRE(!vkCreateInstance(&ci,NULL,&instance));
    VkPhysicalDevice gpu;
    uint32_t count=1;
    REQUIRE(vkEnumeratePhysicalDevices(instance,&count,&gpu)>=0 && count==1);
    VkQueueFamilyProperties queues[32];
    count=32;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu,&count,queues);
    unsigned family=0;
    while (family<count && !(queues[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) ++family;
    REQUIRE(family<count);
    float priority=1;
    VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures features={.shaderStorageImageExtendedFormats=VK_TRUE};
    VkDeviceCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount=1,.pQueueCreateInfos=&qc,.pEnabledFeatures=&features};
    struct radv_context c={0};
    REQUIRE(!vkCreateDevice(gpu,&dc,NULL,&c.device));
    vkGetPhysicalDeviceMemoryProperties(gpu,&c.memory);
#define LOAD(name) c.name=vk##name;
    RADV_FUNCTIONS(LOAD)
#undef LOAD
    VkQueue queue;
    vkGetDeviceQueue(c.device,family,0,&queue);
    VkCommandPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex=family,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
    VkCommandPool pool;
    REQUIRE(!vkCreateCommandPool(c.device,&pi,NULL,&pool));
    VkCommandBufferAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=pool,.commandBufferCount=1};
    VkCommandBuffer cmd;
    REQUIRE(!vkAllocateCommandBuffers(c.device,&ai,&cmd));
    struct barriers barriers={.legacy=vkCmdPipelineBarrier};
    struct generation g;
    struct radv_layers layers;
    REQUIRE(!fg_create(&g,&c,vkGetDeviceProcAddr,barriers,inventory,
                       sizeof inventory/sizeof *inventory,0));
    REQUIRE(radv_layers_create(&layers,&g));
    struct radv_resource inputs[3]={0}, result={0};
    for (unsigned i=0;i<3;i++)
        REQUIRE(!radv_allocate(&c,&inputs[i],VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                i ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R16G16B16A16_SFLOAT,
                (VkExtent3D){64,64,1},0));
    REQUIRE(!radv_allocate(&c,&result,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                           (VkExtent3D){0},128*128*16));
    VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    REQUIRE(!vkBeginCommandBuffer(cmd,&bi));
    fg_initialize(&g,cmd);
    struct radv_resource *images[]={inputs,inputs+1,inputs+2,&layers.old_depth,&g.slots[FG_MOTION],
        &g.slots[FG_DEPTH],&g.slots[FG_MID_DEPTH],&g.slots[FG_RESULT],&g.flow.resources[OF_COLOR]};
    /* Red 50% pane over opaque blue, FG initialized to black.
     * Half-step motion moves the red pane right 8, blue plane left 8. */
    VkClearColorValue colors[]={
        {{0,0,1,1}},{{-16,0,.8f,.5f}},{{.5f,0,.5f,1}},{{.5f}},{{16,0}},
        {{.5f}},{{0}},{{0,0,0,1}},{{0,0,0,1}}};
    VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    for (unsigned i=0;i<sizeof images/sizeof *images;i++) {
        if (i<4)
            radv_transition(barriers,cmd,images[i]->image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
        vkCmdClearColorImage(cmd,images[i]->image,VK_IMAGE_LAYOUT_GENERAL,colors+i,1,&range);
    }
    vkCmdUpdateBuffer(cmd,g.slots[FG_CB].buffer,0,192,(uint32_t[48]){0});
    g.pending_id=2;
    g.reset=1;
    REQUIRE(!radv_layers_record(&layers,&g,cmd,inputs[0].view,inputs[1].view,inputs[2].view));
    g.reset=0;
    REQUIRE(radv_layers_record(&layers,&g,cmd,inputs[0].view,inputs[1].view,inputs[2].view));
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .imageExtent={128,128,1}};
    vkCmdCopyImageToBuffer(cmd,g.slots[FG_RESULT].image,VK_IMAGE_LAYOUT_GENERAL,result.buffer,1,&copy);
    VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                         0,1,&host,0,NULL,0,NULL);
    REQUIRE(!vkEndCommandBuffer(cmd));
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    REQUIRE(!vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));
    REQUIRE(!vkQueueWaitIdle(queue));
    void *map;
    REQUIRE(!vkMapMemory(c.device,result.memory,0,VK_WHOLE_SIZE,0,&map));
    VkMappedMemoryRange memory={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=result.memory,.size=VK_WHOLE_SIZE};
    REQUIRE(!vkInvalidateMappedMemoryRanges(c.device,1,&memory));
    const float *rgba=map;
    const float *left=rgba+4*(64*128+4), *center=rgba+4*(64*128+64), *right=rgba+4*(64*128+124);
    REQUIRE(left[0]==0 && left[2]>.89f);
    REQUIRE(center[0]>.44f && center[0]<.46f && center[2]>.44f && center[2]<.46f);
    REQUIRE(right[0]>.44f && right[2]==0);
    vkUnmapMemory(c.device,result.memory);

    /* An old occluder at .5 disappeared, but midpoint depth still carries
     * the dilated foreground. Only the preserved scene contains green. */
    REQUIRE(!vkResetCommandBuffer(cmd,0));
    REQUIRE(!vkBeginCommandBuffer(cmd,&bi));
    VkClearColorValue gap[]={
        {{0,1,0,0}},{{0,0,.8f,0}},{{0,1,0,1}},{{.5f}},{{0,0}},
        {{.8f}},{{.5f}},{{1,0,0,1}},{{1,0,0,1}}};
    for (unsigned i=0;i<sizeof images/sizeof *images;i++)
        vkCmdClearColorImage(cmd,images[i]->image,VK_IMAGE_LAYOUT_GENERAL,gap+i,1,&range);
    REQUIRE(radv_layers_record(&layers,&g,cmd,inputs[0].view,inputs[1].view,inputs[2].view));
    vkCmdCopyImageToBuffer(cmd,g.slots[FG_RESULT].image,VK_IMAGE_LAYOUT_GENERAL,result.buffer,1,&copy);
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                         0,1,&host,0,NULL,0,NULL);
    REQUIRE(!vkEndCommandBuffer(cmd));
    REQUIRE(!vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));
    REQUIRE(!vkQueueWaitIdle(queue));
    REQUIRE(!vkMapMemory(c.device,result.memory,0,VK_WHOLE_SIZE,0,&map));
    REQUIRE(!vkInvalidateMappedMemoryRanges(c.device,1,&memory));
    rgba=map;
    for (unsigned i=0;i<128*128;i++)
        REQUIRE(rgba[4*i]<.06f && rgba[4*i+1]>.94f && rgba[4*i+2]==0 && rgba[4*i+3]==1);
    vkUnmapMemory(c.device,result.memory);
    /* The same depth change under an opaque blue foreground must not
     * leak green into the portion retained from the red FG estimate. */
    REQUIRE(!vkResetCommandBuffer(cmd,0));
    REQUIRE(!vkBeginCommandBuffer(cmd,&bi));
    gap[1].float32[3]=1;
    gap[2].float32[1]=0;
    gap[2].float32[2]=1;
    gap[5].float32[0]=.5f;
    for (unsigned i=0;i<sizeof images/sizeof *images;i++)
        vkCmdClearColorImage(cmd,images[i]->image,VK_IMAGE_LAYOUT_GENERAL,gap+i,1,&range);
    REQUIRE(radv_layers_record(&layers,&g,cmd,inputs[0].view,inputs[1].view,inputs[2].view));
    vkCmdCopyImageToBuffer(cmd,g.slots[FG_RESULT].image,VK_IMAGE_LAYOUT_GENERAL,result.buffer,1,&copy);
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                         0,1,&host,0,NULL,0,NULL);
    REQUIRE(!vkEndCommandBuffer(cmd));
    REQUIRE(!vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));
    REQUIRE(!vkQueueWaitIdle(queue));
    REQUIRE(!vkMapMemory(c.device,result.memory,0,VK_WHOLE_SIZE,0,&map));
    REQUIRE(!vkInvalidateMappedMemoryRanges(c.device,1,&memory));
    rgba=map;
    for (unsigned i=0;i<128*128;i++)
        REQUIRE(rgba[4*i]>.09f && rgba[4*i+1]==0 && rgba[4*i+2]>.89f);
    vkUnmapMemory(c.device,result.memory);
    vkDestroyCommandPool(c.device,pool,NULL);
    radv_release(&c,&result);
    for (unsigned i=0;i<3;i++) radv_release(&c,inputs+i);
    radv_layers_destroy(&layers,&g);
    fg_destroy(&g);
    REQUIRE(!c.live && !c.allocated);
    vkDestroyDevice(c.device,NULL);
    vkDestroyInstance(instance,NULL);
    puts("Opposing layer motion, translucent overlap and exposed scene passed");
    return 0;
}
