/* Independent installed-SDK client. Synthetic flat scene, no window or VideoOut.
 * All submits, fences, resources and output readbacks belong to this program. */
#include <vulkan/vulkan_core.h>
#include <openframe/fg_vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d failed: %s\n",__LINE__,#x); \
    exit(EXIT_FAILURE); } } while (0)
#define VK(x) CHECK((x)==VK_SUCCESS)
#define TYPE(name) .sType=VK_STRUCTURE_TYPE_##name
typedef struct {
    VkImage image;
    VkImageView view;
    VkDeviceMemory memory;
} texture;
static VkDevice device;
static VkPhysicalDeviceMemoryProperties memory;
static VkCommandBuffer cmd;
static unsigned copies;
static VkImageSubresourceRange whole={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};

/* Fail immediately if the library submits or drains the application queue. */
static VKAPI_ATTR VkResult VKAPI_CALL no_submit(VkQueue q,uint32_t n,const VkSubmitInfo *s,VkFence f)
{
    (void)q; (void)n; (void)s; (void)f;
    fprintf(stderr,"SDK called vkQueueSubmit\n");
    abort();
}

static VKAPI_ATTR VkResult VKAPI_CALL no_wait(VkQueue q)
{
    (void)q;
    fprintf(stderr,"SDK called vkQueueWaitIdle\n");
    abort();
}

static VKAPI_ATTR void VKAPI_CALL count_copy(VkCommandBuffer c,VkImage src,VkImageLayout before,
    VkImage dst,VkImageLayout after,uint32_t n,const VkImageCopy *regions)
{
    CHECK(c==cmd);
    copies++;
    vkCmdCopyImage(c,src,before,dst,after,n,regions);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL resolve_device(VkDevice d,const char *name)
{
    if (!strcmp(name,"vkQueueSubmit")) return (PFN_vkVoidFunction)no_submit;
    if (!strcmp(name,"vkQueueWaitIdle")) return (PFN_vkVoidFunction)no_wait;
    if (!strcmp(name,"vkCmdCopyImage")) return (PFN_vkVoidFunction)count_copy;
    return vkGetDeviceProcAddr(d,name);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL resolve(VkInstance i,const char *name)
{
    if (!strcmp(name,"vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)resolve_device;
    return vkGetInstanceProcAddr(i,name);
}

static VkDeviceMemory allocate(VkMemoryRequirements req,VkMemoryPropertyFlags flags)
{
    unsigned i;
    for (i=0;i<memory.memoryTypeCount;i++)
        if ((req.memoryTypeBits & (1u<<i)) &&
            (memory.memoryTypes[i].propertyFlags&flags)==flags) break;
    CHECK(i<memory.memoryTypeCount);
    VkMemoryAllocateInfo info={TYPE(MEMORY_ALLOCATE_INFO),.allocationSize=req.size,.memoryTypeIndex=i};
    VkDeviceMemory result;
    VK(vkAllocateMemory(device,&info,NULL,&result));
    return result;
}

/* Leave a nonzero aligned prefix in each allocation. Only requested bytes
 * count against the SDK budget, independently of the host's padding. */
typedef struct { unsigned allocated,released; uint64_t bytes; } allocation_stats;
static VkResult provide_memory(void *user,const VkMemoryRequirements *req,uint32_t type,
                               int image,VkDeviceMemory *block,VkDeviceSize *offset)
{
    allocation_stats *stats=user;
    CHECK(type<memory.memoryTypeCount && (req->memoryTypeBits&(1u<<type)));
    CHECK(image==0 || image==1);
    *offset=req->alignment;
    VkMemoryAllocateInfo info={TYPE(MEMORY_ALLOCATE_INFO),.allocationSize=*offset+req->size,
        .memoryTypeIndex=type};
    VkResult rc=vkAllocateMemory(device,&info,NULL,block);
    if (rc==VK_SUCCESS) {
        stats->allocated++;
        stats->bytes+=req->size;
    }
    return rc;
}

static void release_memory(void *user,VkDeviceMemory block,VkDeviceSize offset)
{
    allocation_stats *stats=user;
    CHECK(offset && stats->released<stats->allocated);
    stats->released++;
    vkFreeMemory(device,block,NULL);
}

static texture create_texture(VkFormat format,unsigned width,unsigned height)
{
    texture t;
    VkImageCreateInfo info={TYPE(IMAGE_CREATE_INFO),.imageType=VK_IMAGE_TYPE_2D,
        .extent={width,height,1},.format=format,.samples=VK_SAMPLE_COUNT_1_BIT,.mipLevels=1,.arrayLayers=1,
        .usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|
               VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VK(vkCreateImage(device,&info,NULL,&t.image));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device,t.image,&req);
    t.memory=allocate(req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK(vkBindImageMemory(device,t.image,t.memory,0));
    VkImageViewCreateInfo view={TYPE(IMAGE_VIEW_CREATE_INFO),.image=t.image,
        .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=format,.subresourceRange=whole};
    VK(vkCreateImageView(device,&view,NULL,&t.view));
    return t;
}

static void clear(texture t,float r,float g,float b)
{
    VkImageMemoryBarrier init={TYPE(IMAGE_MEMORY_BARRIER),.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout=VK_IMAGE_LAYOUT_GENERAL,.image=t.image,.subresourceRange=whole,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,0,NULL,0,NULL,1,&init);
    VkClearColorValue value={.float32={r,g,b,1}};
    vkCmdClearColorImage(cmd,t.image,VK_IMAGE_LAYOUT_GENERAL,&value,1,&whole);
}

static void barrier(VkPipelineStageFlags src,VkPipelineStageFlags dst,
                    VkAccessFlags writes,VkAccessFlags reads)
{
    VkMemoryBarrier dep={TYPE(MEMORY_BARRIER),.srcAccessMask=writes,.dstAccessMask=reads};
    vkCmdPipelineBarrier(cmd,src,dst,0,1,&dep,0,NULL,0,NULL);
}

int main(void)
{
    VkApplicationInfo app={TYPE(APPLICATION_INFO),.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo startup={TYPE(INSTANCE_CREATE_INFO),.pApplicationInfo=&app};
    VkInstance instance;
    VK(vkCreateInstance(&startup,NULL,&instance));
    VkPhysicalDevice gpu;
    uint32_t n=1;
    VkResult result=vkEnumeratePhysicalDevices(instance,&n,&gpu);
    CHECK(n && (result==VK_SUCCESS || result==VK_INCOMPLETE));
    vkGetPhysicalDeviceMemoryProperties(gpu,&memory);
    VkQueueFamilyProperties families[32];
    n=32;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,families);
    uint32_t family=0;
    while (family<n && !(families[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) family++;
    CHECK(family<n);
    float priority=1;
    VkDeviceQueueCreateInfo q={TYPE(DEVICE_QUEUE_CREATE_INFO),.queueFamilyIndex=family,
        .queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures features={.shaderStorageImageExtendedFormats=VK_TRUE};
    VkDeviceCreateInfo dev={TYPE(DEVICE_CREATE_INFO),.queueCreateInfoCount=1,
        .pQueueCreateInfos=&q,.pEnabledFeatures=&features};
    VK(vkCreateDevice(gpu,&dev,NULL,&device));
    VkQueue queue;
    vkGetDeviceQueue(device,family,0,&queue);
    VkCommandPool pool;
    VkCommandPoolCreateInfo pool_info={TYPE(COMMAND_POOL_CREATE_INFO),.queueFamilyIndex=family};
    VK(vkCreateCommandPool(device,&pool_info,NULL,&pool));
    VkCommandBufferAllocateInfo command={TYPE(COMMAND_BUFFER_ALLOCATE_INFO),
        .commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VK(vkAllocateCommandBuffers(device,&command,&cmd));
    VkFence fence;
    VkFenceCreateInfo fence_info={TYPE(FENCE_CREATE_INFO)};
    VK(vkCreateFence(device,&fence_info,NULL,&fence));
    VkBuffer readback;
    VkBufferCreateInfo buffer={TYPE(BUFFER_CREATE_INFO),.size=1920u*1080*8,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VK(vkCreateBuffer(device,&buffer,NULL,&readback));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device,readback,&req);
    VkDeviceMemory host=allocate(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK(vkBindBufferMemory(device,readback,host,0));
    void *mapped;
    VK(vkMapMemory(device,host,0,VK_WHOLE_SIZE,0,&mapped));
    of_fsr_radv_device adapter={OF_FSR_VERSION,sizeof adapter,instance,gpu,device,resolve,family,0};
    CHECK(of_fg_budget()==(256ull<<20));
    const char *error=NULL;
    CHECK(!of_fg_create(&adapter,1,&error));
    of_fg_config unsupported={.width=1920,.height=720,.budget=of_fg_budget()};
    CHECK(!of_fg_required(&adapter,&unsupported));
    CHECK(!of_fg_create_ex(&adapter,&unsupported,&error));
    unsigned char *reference=malloc(2u*1920*1080*8);
    CHECK(reference);
    for (int profile=0;profile<4;profile++) {
        int borrow=profile%2;
        unsigned w=profile<2?1920:1280,h=profile<2?1080:720;
        of_fg_config config={.width=w,.height=h,.borrow_inputs=borrow,.budget=of_fg_budget()};
        allocation_stats stats={0};
        if (borrow) {
            config.allocate=provide_memory;
            config.release=release_memory;
            config.user=&stats;
        }
        uint64_t required=of_fg_required(&adapter,&config);
        CHECK(required && required<=config.budget && !stats.allocated);
        config.budget=required-1;
        CHECK(!of_fg_create_ex(&adapter,&config,&error));
        CHECK(stats.released==stats.allocated);
        stats=(allocation_stats){0};
        config.budget=required;
        of_fg_context *fg=profile?of_fg_create_ex(&adapter,&config,&error):
                                 of_fg_create(&adapter,of_fg_budget(),&error);
        if (!fg) fprintf(stderr,"create: %s\n",error?error:"unknown");
        CHECK(fg && !of_fg_complete(fg));
        copies=0;
        if (borrow) CHECK(stats.bytes==required);
        enum { FRONT, REACTIVE, MOTION, OUTPUT, DEPTH0, DEPTH1, COUNT };
        const VkFormat formats[COUNT]={VK_FORMAT_R32G32B32A32_SFLOAT,VK_FORMAT_R32_SFLOAT,
            VK_FORMAT_R32G32_SFLOAT,VK_FORMAT_R16G16B16A16_SFLOAT,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R32_SFLOAT};
        texture t[COUNT];
        for (int j=0;j<COUNT;j++) t[j]=create_texture(formats[j],w,h);
        for (unsigned i=0;i<4;i++) {
            VK(vkResetCommandPool(device,pool,0));
            VkCommandBufferBeginInfo begin={TYPE(COMMAND_BUFFER_BEGIN_INFO)};
            VK(vkBeginCommandBuffer(cmd,&begin));
            texture depth=t[DEPTH0+i%2],previous=t[DEPTH0+(i+1)%2];
            if (!i) clear(previous,.5f,0,0);
            clear(depth,.5f,0,0);
            clear(t[MOTION],0,0,0);
            clear(t[REACTIVE],0,0,0);
            clear(t[OUTPUT],0,0,0);
            /* A cut reverses the color gradient across channels. */
            clear(t[FRONT],i<2?.125f:.5f,.25f,i<2?.5f:.125f);
            barrier(VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                    VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT);
            of_fg_frame frame={
                .depth=borrow?VK_NULL_HANDLE:depth.image,.motion=borrow?VK_NULL_HANDLE:t[MOTION].image,
                .front=t[FRONT].view,.reactive_view=t[REACTIVE].view,
                .output=t[OUTPUT].image,.output_view=t[OUTPUT].view,
                .delta_seconds=1.f/30,.tan_half_fov=1,.far_plane=150,.reset=i==2
            };
            if (borrow) {
                frame.depth_view=depth.view;
                frame.motion_view=t[MOTION].view;
                frame.previous_depth_view=previous.view;
            }
            int generated=-1;
            of_fg_frame invalid=frame;
            invalid.front=VK_NULL_HANDLE;
            CHECK(!of_fg_record(fg,cmd,&invalid,&generated,&error));
            if (borrow) {
                invalid=frame;
                invalid.previous_depth_view=VK_NULL_HANDLE;
                CHECK(!of_fg_record(fg,cmd,&invalid,&generated,&error));
            }
            CHECK(!of_fg_complete(fg));
            int ok=of_fg_record(fg,cmd,&frame,&generated,&error);
            if (!ok) fprintf(stderr,"record: %s\n",error?error:"unknown");
            CHECK(ok && generated==(int)(i%2));
            VkImageView before,after;
            CHECK(of_fg_pending_views(fg,&before,&after) && after && !!before==generated);
            int unused;
            CHECK(!of_fg_record(fg,cmd,&frame,&unused,&error));
            if (generated) {
                barrier(VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
                VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                    .imageExtent={w,h,1}};
                vkCmdCopyImageToBuffer(cmd,t[OUTPUT].image,VK_IMAGE_LAYOUT_GENERAL,readback,1,&region);
                barrier(VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                        VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
            }
            VK(vkEndCommandBuffer(cmd));
            VkSubmitInfo submit={TYPE(SUBMIT_INFO),.commandBufferCount=1,.pCommandBuffers=&cmd};
            VK(vkResetFences(device,1,&fence));
            VK(vkQueueSubmit(queue,1,&submit,fence));
            VK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX));
            CHECK(of_fg_complete(fg) && !of_fg_complete(fg));
            CHECK(!of_fg_pending_views(fg,&before,&after));
            CHECK(of_fg_peak(fg)==required);
            if (borrow) CHECK(stats.bytes==required && !copies);
            if (generated) {
                size_t bytes=(size_t)w*h*8;
                unsigned char *pair=reference+(i/2)*bytes;
                if (borrow) CHECK(!memcmp(mapped,pair,bytes));
                else memcpy(pair,mapped,bytes);
                /* Positive, finite FP16 encodings preserve channel order. */
                uint16_t rgb[3];
                memcpy(rgb,(unsigned char *)mapped+((h/2)*w+w/2)*8,sizeof rgb);
                unsigned low=i<2?0:2,high=2-low;
                CHECK(rgb[low]>0 && rgb[low]<rgb[1] && rgb[1]<rgb[high] && rgb[high]<0x7c00);
            }
        }
        of_fg_destroy(fg);
        CHECK(stats.released==stats.allocated);
        for (int j=0;j<COUNT;j++) {
            vkDestroyImageView(device,t[j].view,NULL);
            vkDestroyImage(device,t[j].image,NULL);
            vkFreeMemory(device,t[j].memory,NULL);
        }
        CHECK(copies==(borrow?0u:8u));
        printf("Synthetic %ux%u %s inputs passed, peak %llu bytes, %u vkCmdCopyImage calls\n",
               w,h,borrow?"borrowed":"copied",(unsigned long long)required,copies);
    }
    free(reference);
    vkUnmapMemory(device,host);
    vkDestroyBuffer(device,readback,NULL);
    vkFreeMemory(device,host,NULL);
    vkDestroyFence(device,fence,NULL);
    vkDestroyCommandPool(device,pool,NULL);
    vkDestroyDevice(device,NULL);
    vkDestroyInstance(instance,NULL);
    return 0;
}
