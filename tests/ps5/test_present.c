/* Synthetic Vulkan host test. Use a software device with external host memory.
 * Verify RGBA32F conversion and every pixel against the viewer CPU path. */
#define _POSIX_C_SOURCE 200112L
#include "present.h"
#include "compare.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=3840,H=2160,N=W*H };
static uint32_t source[N];
static uint32_t expected[RADV_PRESENT_STRIDE/4] __attribute__((aligned(64)));

int main(void)
{
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_1};
    VkInstanceCreateInfo ic={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VkInstance inst;
    assert(!vkCreateInstance(&ic,NULL,&inst));
    VkPhysicalDevice gpu;
    uint32_t count=1;
    assert(!vkEnumeratePhysicalDevices(inst,&count,&gpu) && count==1);
    float priority=1;
    VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueCount=1,.pQueuePriorities=&priority};
    const char *ext=VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME;
    VkDeviceCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,
        .pQueueCreateInfos=&qc,.enabledExtensionCount=1,.ppEnabledExtensionNames=&ext};
    struct radv_context c={0};
    assert(!vkCreateDevice(gpu,&dc,NULL,&c.device));
    vkGetPhysicalDeviceMemoryProperties(gpu,&c.memory);
#define LINK(name) c.name=vk##name;
    RADV_FUNCTIONS(LINK)
#undef LINK
    VkQueue queue;
    vkGetDeviceQueue(c.device,0,0,&queue);
    void *base=NULL;
    assert(!posix_memalign(&base,2u<<20,RADV_PRESENT_STRIDE*RADV_PRESENT_SLOTS));
    memset(base,0,RADV_PRESENT_STRIDE*RADV_PRESENT_SLOTS);
    struct radv_present p={0};
    assert(!radv_present_init(&p,&c,vkGetDeviceProcAddr,(char *)base+1));
    assert(radv_present_init(&p,&c,vkGetDeviceProcAddr,base));
    struct radv_resource pixels,src;
    assert(!radv_allocate(&c,&src,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        VK_FORMAT_R32G32B32A32_SFLOAT,(VkExtent3D){W,H,1},0));
    assert(!radv_allocate(&c,&pixels,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
        (VkExtent3D){0},16*N));
    void *data;
    assert(!vkMapMemory(c.device,pixels.memory,0,VK_WHOLE_SIZE,0,&data));
    float table[256];
    for (unsigned i=0;i<256;i++) {
        float s=i/255.f;
        table[i]=s<=.04045f ? s/12.92f : powf((s+.055f)/1.055f,2.4f);
    }
    for (unsigned i=0;i<N;i++) {
        source[i]=0xff000000u | i;
        float *v=(float *)data+4*i;
        v[0]=table[i>>16]; v[1]=table[(i>>8)&255]; v[2]=table[i&255]; v[3]=1.f;
    }
    VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=pixels.memory,.size=VK_WHOLE_SIZE};
    assert(!vkFlushMappedMemoryRanges(c.device,1,&range));
    vkUnmapMemory(c.device,pixels.memory);
    sp_scanout(expected,source,&(sp_compare){.hidden=1},0);
    VkCommandPoolCreateInfo pool_info={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    VkCommandPool pool;
    assert(!vkCreateCommandPool(c.device,&pool_info,NULL,&pool));
    VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=pool,.commandBufferCount=1};
    VkCommandBuffer cmd;
    assert(!vkAllocateCommandBuffers(c.device,&alloc,&cmd));
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    assert(!vkBeginCommandBuffer(cmd,&begin));
    radv_transition((struct barriers){.legacy=vkCmdPipelineBarrier},cmd,src.image,
        VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,
        VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={W,H,1}};
    vkCmdCopyBufferToImage(cmd,pixels.buffer,src.image,VK_IMAGE_LAYOUT_GENERAL,1,&copy);
    assert(!radv_present_record(&p,cmd,&src,RADV_PRESENT_SLOTS));
    assert(radv_present_record(&p,cmd,&src,3));
    assert(radv_present_record(&p,cmd,&src,0));
    assert(!vkEndCommandBuffer(cmd));
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    assert(!vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));
    assert(!vkQueueWaitIdle(queue));
    assert(!memcmp(base,expected,sizeof expected));
    assert(!memcmp((char *)base+3*RADV_PRESENT_STRIDE,expected,sizeof expected));
    for (unsigned i=RADV_PRESENT_STRIDE/4;i<3*RADV_PRESENT_STRIDE/4;i++)
        assert(!((uint32_t *)base)[i]);
    /* Repeat with visible glyphs and the panel, then explicitly hide them.
     * Both the generated and real slot must reflect exactly one snapshot. */
    for (unsigned visible=1;;visible=0) {
        sp_compare stats={.hidden=!visible,.mode=SP_FG|SP_UP,.sharpness=2,.capped=1,
            .samples=1,.real10=300,.shown10=599,.notice_frames=20,.notice=1};
        sp_scanout(expected,source,&stats,1);
        struct radv_hud hud;
        sp_hud_data(&stats,&hud,1);
        assert(!vkResetCommandPool(c.device,pool,0));
        assert(!vkBeginCommandBuffer(cmd,&begin));
        struct radv_hud invalid={.width=1};
        assert(!radv_present_hud(&p,cmd,&invalid));
        assert(radv_present_hud(&p,cmd,visible?&hud:NULL));
        assert(radv_present_record(&p,cmd,&src,1));
        assert(radv_present_record(&p,cmd,&src,2));
        assert(!vkEndCommandBuffer(cmd));
        assert(!vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));
        assert(!vkQueueWaitIdle(queue));
        for (unsigned i=1;i<=2;i++)
            assert(!memcmp((char *)base+i*RADV_PRESENT_STRIDE,expected,sizeof expected));
        if (!visible) break;
    }
    vkDestroyCommandPool(c.device,pool,NULL);
    radv_present_destroy(&p);
    radv_release(&c,&src);
    radv_release(&c,&pixels);
    assert(!c.live && !c.allocated);
    free(base);
    vkDestroyDevice(c.device,NULL);
    vkDestroyInstance(inst,NULL);
    puts("4K GPU presentation matched all 8294400 synthetic pixels in both slots with HUD on and off");
    return 0;
}
