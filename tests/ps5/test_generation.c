/* Host Vulkan smoke check. Build against inventory.h from inventory.mjs.
 * All image inputs are synthetic, including the wide Sponza profile. */
#include "readback.h"
#include "inventory.h"
#include <stdio.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"check failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void fill(VkCommandBuffer cmd, VkImage image, float value)
{
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    VkClearColorValue color = {.float32={value,value,value,1}};
    vkCmdClearColorImage(cmd,image,VK_IMAGE_LAYOUT_GENERAL,&color,1,&range);
}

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
    const VkExtent2D sizes[]={{64,64},{512,288},{960,540},{1920,1080}};
    for (unsigned wide=0; wide<4; ++wide) for (unsigned combined=0; combined<2; ++combined) {
        struct generation g;
        VkExtent2D render=sizes[wide];
        VkExtent2D display={render.width*2,render.height*2};
        REQUIRE(!fg_create_sized(&g,&c,vkGetDeviceProcAddr,barriers,inventory,
                                 sizeof inventory/sizeof *inventory,combined,render,display));
        if (combined) {
            REQUIRE(g.temporal.borrowed_output);
            REQUIRE(g.temporal.slots[OUTPUT].image == g.slots[FG_RESULT].image);
            REQUIRE(g.temporal.slots[INTERNAL].image != g.slots[FG_RESULT].image);
        }
        if (wide>=2) {
            unsigned luma[]={2160,1080,540,270,135,67,33,16};
            unsigned vectors[]={270,135,68,34,17,9,5,3};
            for (unsigned j=0;j<FLOW_LEVELS;j++) {
                unsigned k=j+(wide==2);
                REQUIRE(g.flow.resources[OF_LUMA+j].extent.height==luma[k]);
                REQUIRE(g.flow.resources[OF_RAW+j].extent.height==vectors[k]);
                REQUIRE(g.flow.resources[OF_FILTERED+j].extent.height==vectors[k]);
            }
            REQUIRE(g.flow.steps[6].groups[1]==wide); /* 5 or 9 rows in the first upscale */
            REQUIRE(g.slots[FG_GAME].extent.height==render.height/2 && g.slots[FG_COLOR].extent.height==render.height);
            if (combined) {
                /* Inspect the dispatch trace without submitting or committing history. */
                VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
                struct temporal_trace trace[TEMPORAL_PASSES];
                struct temporal_frame frame={.near_plane=.05f,.far_plane=150,.tan_half_fov=.5f,
                    .pre_exposure=1,.exposure=1,.delta_seconds=.033f,.reset=1};
                unsigned x[][7]={{120,15,15,60,120,120,240},{240,30,30,120,240,240,480}};
                unsigned y[][7]={{68,9,9,34,68,68,135},{135,17,17,68,135,135,270}};
                REQUIRE(!vkBeginCommandBuffer(cmd,&bi));
                temporal_initialize(&g.temporal,cmd);
                REQUIRE(temporal_record(&g.temporal,cmd,&frame,trace));
                for (unsigned j=0;j<TEMPORAL_PASSES;j++) {
                    REQUIRE(trace[j].groups[0]==x[wide-2][j] && trace[j].groups[1]==y[wide-2][j]);
                    REQUIRE(trace[j].spd[0]==(wide==2?9u:10u) && trace[j].spd[1]==(wide==2?135u:510u));
                }
                REQUIRE(!vkEndCommandBuffer(cmd));
                REQUIRE(!vkResetCommandBuffer(cmd,0));
            }
        }
        struct radv_resource result={0};
        REQUIRE(!radv_allocate(&c,&result,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                               (VkExtent3D){0},display.width*display.height*16));
        for (unsigned i=0;i<3;i++) {
            VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            REQUIRE(!vkBeginCommandBuffer(cmd,&bi));
            if (!i) fg_initialize(&g,cmd);
            if (combined) {
                for (unsigned j=COLOR;j<=COMPOSITION;j++)
                    fill(cmd,g.temporal.slots[j].image,j==COLOR || j==DEPTH ? .5f : 0);
            } else {
                fill(cmd,g.flow.resources[OF_COLOR].image,.5f);
                fill(cmd,g.slots[FG_DEPTH].image,.5f);
                fill(cmd,g.slots[FG_MOTION].image,0);
            }
            struct fg_trace trace;
            struct temporal_frame frame={.near_plane=.05f,.far_plane=150,.tan_half_fov=.5f,
                .pre_exposure=1,.exposure=1,.delta_seconds=.033f,.reset=i==2};
            REQUIRE(wide ? fg_record_frame(&g,cmd,i+1,&frame,&trace) : fg_record(&g,cmd,i+1,i==2,&trace));
            REQUIRE(trace.passes==(i==1 ? 10u : 2u) && !!trace.generated==(i==1));
            REQUIRE(trace.constants[11]==(i!=1) && trace.upscales==combined);
            REQUIRE(!fg_record(&g,cmd,i+2,0,&trace));
            if (!wide) {
                for (unsigned j=0;j<trace.passes;j++) {
                    const struct fg_reference *ref=&fg_oracle[(i==1 ? 2 : 0)+j];
                    REQUIRE(!strcmp(trace.files[j],ref->file));
                    REQUIRE(!memcmp(trace.constants,ref->constants,sizeof trace.constants));
                    REQUIRE(trace.groups[j]==ref->groups && trace.groups_y[j]==ref->groups);
                }
            } else if (wide==1) {
                unsigned x[]={64,64,64,64,8,16,64,128,16,128};
                unsigned y[]={36,36,36,36,5,9,36,72,9,72};
                REQUIRE(!memcmp(trace.groups,x,trace.passes*sizeof *x));
                REQUIRE(!memcmp(trace.groups_y,y,trace.passes*sizeof *y));
                REQUIRE(trace.constants[0]==512 && trace.constants[1]==288 &&
                        trace.constants[2]==1024 && trace.constants[3]==576);
            } else if (wide==2) {
                unsigned x[]={120,120,120,120,15,30,120,240,30,240};
                unsigned y[]={68,68,68,68,9,17,68,135,17,135};
                REQUIRE(!memcmp(trace.groups,x,trace.passes*sizeof *x));
                REQUIRE(!memcmp(trace.groups_y,y,trace.passes*sizeof *y));
                REQUIRE(trace.constants[0]==960 && trace.constants[1]==540 &&
                        trace.constants[2]==1920 && trace.constants[3]==1080);
            } else {
                unsigned x[]={240,240,240,240,30,60,240,480,60,480};
                unsigned y[]={135,135,135,135,17,34,135,270,34,270};
                REQUIRE(!memcmp(trace.groups,x,trace.passes*sizeof *x));
                REQUIRE(!memcmp(trace.groups_y,y,trace.passes*sizeof *y));
                REQUIRE(trace.constants[0]==1920 && trace.constants[1]==1080 &&
                        trace.constants[2]==3840 && trace.constants[3]==2160);
            }
            if (trace.generated) {
                VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                    .imageExtent={display.width,display.height,1}};
                vkCmdCopyImageToBuffer(cmd,trace.generated,VK_IMAGE_LAYOUT_GENERAL,result.buffer,1,&copy);
                VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                    .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
                vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                                     0,1,&host,0,NULL,0,NULL);
            }
            REQUIRE(!vkEndCommandBuffer(cmd));
            VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
            REQUIRE(!vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));
            REQUIRE(!vkQueueWaitIdle(queue));
            if (trace.generated) {
                void *map;
                REQUIRE(!vkMapMemory(c.device,result.memory,0,VK_WHOLE_SIZE,0,&map));
                VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                    .memory=result.memory,.size=VK_WHOLE_SIZE};
                REQUIRE(!vkInvalidateMappedMemoryRanges(c.device,1,&range));
                const float *rgba=map;
                for (unsigned j=0;j<display.width*display.height*4;j++)
                    if (j%4!=3) REQUIRE(rgba[j]>.48f && rgba[j]<.52f);
                vkUnmapMemory(c.device,result.memory);
            }
            fg_commit(&g);
            REQUIRE(g.slots[FG_PREVIOUS].image==trace.current);
        }
        radv_release(&c,&result);
        fg_destroy(&g);
        REQUIRE(!c.live && !c.allocated);
        printf("%ux%u combined=%u passed\n",display.width,display.height,combined);
    }
    vkDestroyCommandPool(c.device,pool,NULL);
    vkDestroyDevice(c.device,NULL);
    vkDestroyInstance(instance,NULL);
    return 0;
}
