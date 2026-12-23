/* Synchronous offscreen baseline shared between PS5 RADV and host Vulkan. */
#include "render.h"
#ifdef LAB_LIVE41
#include "../present/ogm/ogm.h"
#endif
#ifdef OF_ENABLE_RADV
#include <openframe/fsr31.h>
#endif
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <vulkan/vulkan_core.h>
#include "sp_vert.h"
#include "sp_frag.h"

#ifdef SP_PS5
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance, const char *);
#define RESOLVE vk_icdGetInstanceProcAddr
#else
#define RESOLVE vkGetInstanceProcAddr
#endif

struct buffer { VkBuffer handle; VkDeviceMemory memory; void *map; };
struct image { VkImage handle; VkDeviceMemory memory; VkImageView view; };
struct sp_renderer {
#if defined(LAB_BENCH9) || defined(LAB_SCENE68)
    uint64_t live_bytes,peak_bytes,staging_bytes;
#endif
#ifdef SP_HANGAR
    #include "../hangar/state.inc"
#endif
    VkInstance instance;
    VkPhysicalDevice gpu;
    uint32_t family;
    VkDevice device;
    VkPhysicalDeviceMemoryProperties memory;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkQueue queue;
    VkExtent2D extent, capacity;
    unsigned levels;
    VkBool32 anisotropy;
    VkRenderPass pass;
    VkFramebuffer frame;
#ifdef LAB_ASYNC69
    VkFramebuffer second69;
    unsigned slot69;
#endif
#ifdef SP_EMBEDDED
    VkFramebuffer alternate;
    struct image previous;
    uint64_t extra_bytes;
#endif
    VkShaderModule modules[2];
    VkDescriptorPool descriptors;
    VkDescriptorSetLayout layout;
    VkDescriptorSet set;
    VkPipelineLayout pipeline_layout;
    VkPipeline pipeline, foreground, glass;
    VkBool32 blend, import_host;
    VkSampler sampler;
    struct image color, depth, texture[3];
    struct image inputs[7];
    struct buffer vertices, indices, pixels, staging;
    struct buffer rotors, faces;
    float poses[6][8], times[2];
    unsigned pose;
    int objects;
    uint32_t count;
    const char *error;
    PFN_vkDestroyInstance vkDestroyInstance;
    PFN_vkAllocateCommandBuffers vkAllocateCommandBuffers;
    PFN_vkAllocateDescriptorSets vkAllocateDescriptorSets;
    PFN_vkAllocateMemory vkAllocateMemory;
    PFN_vkBeginCommandBuffer vkBeginCommandBuffer;
    PFN_vkBindBufferMemory vkBindBufferMemory;
    PFN_vkBindImageMemory vkBindImageMemory;
    PFN_vkCmdBeginRenderPass vkCmdBeginRenderPass;
    PFN_vkCmdBindDescriptorSets vkCmdBindDescriptorSets;
    PFN_vkCmdBindIndexBuffer vkCmdBindIndexBuffer;
    PFN_vkCmdBindPipeline vkCmdBindPipeline;
    PFN_vkCmdBindVertexBuffers vkCmdBindVertexBuffers;
    PFN_vkCmdCopyBufferToImage vkCmdCopyBufferToImage;
    PFN_vkCmdCopyImageToBuffer vkCmdCopyImageToBuffer;
    PFN_vkCmdDrawIndexed vkCmdDrawIndexed;
    PFN_vkCmdEndRenderPass vkCmdEndRenderPass;
    PFN_vkCmdPipelineBarrier vkCmdPipelineBarrier;
    PFN_vkCmdPushConstants vkCmdPushConstants;
    PFN_vkCmdSetViewport vkCmdSetViewport;
    PFN_vkCmdSetScissor vkCmdSetScissor;
    PFN_vkGetPhysicalDeviceFormatProperties vkGetPhysicalDeviceFormatProperties;
    PFN_vkGetPhysicalDeviceFeatures vkGetPhysicalDeviceFeatures;
    PFN_vkCreateBuffer vkCreateBuffer;
    PFN_vkCreateCommandPool vkCreateCommandPool;
    PFN_vkCreateDescriptorPool vkCreateDescriptorPool;
    PFN_vkCreateDescriptorSetLayout vkCreateDescriptorSetLayout;
    PFN_vkCreateDevice vkCreateDevice;
    PFN_vkCreateFramebuffer vkCreateFramebuffer;
    PFN_vkCreateGraphicsPipelines vkCreateGraphicsPipelines;
    PFN_vkCreateImage vkCreateImage;
    PFN_vkCreateImageView vkCreateImageView;
    PFN_vkCreatePipelineLayout vkCreatePipelineLayout;
    PFN_vkCreateRenderPass vkCreateRenderPass;
    PFN_vkCreateSampler vkCreateSampler;
    PFN_vkCreateShaderModule vkCreateShaderModule;
    PFN_vkDestroyBuffer vkDestroyBuffer;
    PFN_vkDestroyCommandPool vkDestroyCommandPool;
    PFN_vkDestroyDescriptorPool vkDestroyDescriptorPool;
    PFN_vkDestroyDescriptorSetLayout vkDestroyDescriptorSetLayout;
    PFN_vkDestroyDevice vkDestroyDevice;
    PFN_vkDestroyFramebuffer vkDestroyFramebuffer;
    PFN_vkDestroyImage vkDestroyImage;
    PFN_vkDestroyImageView vkDestroyImageView;
    PFN_vkDestroyPipeline vkDestroyPipeline;
    PFN_vkDestroyPipelineLayout vkDestroyPipelineLayout;
    PFN_vkDestroyRenderPass vkDestroyRenderPass;
    PFN_vkDestroySampler vkDestroySampler;
    PFN_vkDestroyShaderModule vkDestroyShaderModule;
    PFN_vkDeviceWaitIdle vkDeviceWaitIdle;
    PFN_vkEndCommandBuffer vkEndCommandBuffer;
    PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices;
    PFN_vkFreeMemory vkFreeMemory;
    PFN_vkGetBufferMemoryRequirements vkGetBufferMemoryRequirements;
    PFN_vkGetDeviceQueue vkGetDeviceQueue;
    PFN_vkGetImageMemoryRequirements vkGetImageMemoryRequirements;
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties;
    PFN_vkMapMemory vkMapMemory;
    PFN_vkQueueSubmit vkQueueSubmit;
    PFN_vkQueueWaitIdle vkQueueWaitIdle;
    PFN_vkResetCommandBuffer vkResetCommandBuffer;
    PFN_vkUnmapMemory vkUnmapMemory;
    PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets;
};

#define FAIL(reason) do { r->error = reason; return 0; } while (0)
#define CHECK(call) do { if ((call) != VK_SUCCESS) FAIL(#call); } while (0)
#define TYPE(name) .sType = VK_STRUCTURE_TYPE_##name

static int setup(sp_renderer *r)
{
    VkApplicationInfo app = {TYPE(APPLICATION_INFO), .pApplicationName="OpenFrame Sponza",
                             .apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo ci = {TYPE(INSTANCE_CREATE_INFO), .pApplicationInfo=&app};
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)RESOLVE(NULL,"vkCreateInstance");
    if (!create) FAIL("instance resolver");
    CHECK(create(&ci,NULL,&r->instance));
#define LOAD(name) do { r->name = (PFN_##name)RESOLVE(r->instance,#name); if (!r->name) FAIL(#name); } while (0)
    LOAD(vkDestroyInstance);
    LOAD(vkAllocateCommandBuffers);
    LOAD(vkAllocateDescriptorSets);
    LOAD(vkAllocateMemory);
    LOAD(vkBeginCommandBuffer);
    LOAD(vkBindBufferMemory);
    LOAD(vkBindImageMemory);
    LOAD(vkCmdBeginRenderPass);
    LOAD(vkCmdBindDescriptorSets);
    LOAD(vkCmdBindIndexBuffer);
    LOAD(vkCmdBindPipeline);
    LOAD(vkCmdBindVertexBuffers);
    LOAD(vkCmdCopyBufferToImage);
    LOAD(vkCmdCopyImageToBuffer);
    LOAD(vkCmdDrawIndexed);
    LOAD(vkCmdEndRenderPass);
    LOAD(vkCmdPipelineBarrier);
    LOAD(vkCmdPushConstants);
    LOAD(vkCmdSetViewport);
    LOAD(vkCmdSetScissor);
    LOAD(vkGetPhysicalDeviceFormatProperties);
    LOAD(vkGetPhysicalDeviceFeatures);
    LOAD(vkCreateBuffer);
    LOAD(vkCreateCommandPool);
    LOAD(vkCreateDescriptorPool);
    LOAD(vkCreateDescriptorSetLayout);
    LOAD(vkCreateDevice);
    LOAD(vkCreateFramebuffer);
    LOAD(vkCreateGraphicsPipelines);
    LOAD(vkCreateImage);
    LOAD(vkCreateImageView);
    LOAD(vkCreatePipelineLayout);
    LOAD(vkCreateRenderPass);
    LOAD(vkCreateSampler);
    LOAD(vkCreateShaderModule);
    LOAD(vkDestroyBuffer);
    LOAD(vkDestroyCommandPool);
    LOAD(vkDestroyDescriptorPool);
    LOAD(vkDestroyDescriptorSetLayout);
    LOAD(vkDestroyDevice);
    LOAD(vkDestroyFramebuffer);
    LOAD(vkDestroyImage);
    LOAD(vkDestroyImageView);
    LOAD(vkDestroyPipeline);
    LOAD(vkDestroyPipelineLayout);
    LOAD(vkDestroyRenderPass);
    LOAD(vkDestroySampler);
    LOAD(vkDestroyShaderModule);
    LOAD(vkDeviceWaitIdle);
    LOAD(vkEndCommandBuffer);
    LOAD(vkEnumeratePhysicalDevices);
    LOAD(vkFreeMemory);
    LOAD(vkGetBufferMemoryRequirements);
    LOAD(vkGetDeviceQueue);
    LOAD(vkGetImageMemoryRequirements);
    LOAD(vkGetPhysicalDeviceMemoryProperties);
    LOAD(vkGetPhysicalDeviceQueueFamilyProperties);
    LOAD(vkMapMemory);
    LOAD(vkQueueSubmit);
    LOAD(vkQueueWaitIdle);
    LOAD(vkResetCommandBuffer);
    LOAD(vkUnmapMemory);
    LOAD(vkUpdateDescriptorSets);
#undef LOAD
    uint32_t count=1;
    VkPhysicalDevice gpu;
    VkResult result=r->vkEnumeratePhysicalDevices(r->instance,&count,&gpu);
    if ((result!=VK_SUCCESS && result!=VK_INCOMPLETE) || !count) FAIL("physical device");
    r->vkGetPhysicalDeviceMemoryProperties(gpu,&r->memory);
    VkQueueFamilyProperties queues[32];
    count=32;
    r->vkGetPhysicalDeviceQueueFamilyProperties(gpu,&count,queues);
    uint32_t family=0;
    VkQueueFlags wanted=VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT;
    while (family<count && (queues[family].queueFlags & wanted)!=wanted) ++family;
    if (family==count) FAIL("graphics and compute queue");
    r->gpu=gpu;
    r->family=family;
    float priority=1;
    VkDeviceQueueCreateInfo qc={TYPE(DEVICE_QUEUE_CREATE_INFO),.queueFamilyIndex=family,
        .queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures available;
    r->vkGetPhysicalDeviceFeatures(gpu,&available);
    if (r->levels && !available.textureCompressionBC) FAIL("BC7 unavailable");
    r->anisotropy=available.samplerAnisotropy;
    /* Keep the apertures open on devices without independent float blending. */
    VkFormatProperties fmt;
    r->vkGetPhysicalDeviceFormatProperties(gpu,VK_FORMAT_R32G32B32A32_SFLOAT,&fmt);
    if (!available.independentBlend) FAIL("independent attachment writes unavailable");
    r->blend=!!(fmt.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT);
#ifdef SP_FP16
    r->vkGetPhysicalDeviceFormatProperties(gpu,VK_FORMAT_R16G16B16A16_SFLOAT,&fmt);
    VkFormatFeatureFlags required=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT;
    if ((fmt.optimalTilingFeatures&required)!=required) FAIL("RGBA16F display storage or blit unsupported");
#endif
#ifdef SP_COMPACT
    r->vkGetPhysicalDeviceFormatProperties(gpu,VK_FORMAT_R16_UINT,&fmt);
    VkFormatFeatureFlags luma=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
    if (!available.shaderStorageImageExtendedFormats || (fmt.optimalTilingFeatures&luma)!=luma)
        FAIL("R16_UINT flow storage or sampling unsupported");
#endif
    VkPhysicalDeviceFeatures features={.shaderStorageImageExtendedFormats=VK_TRUE,
        .independentBlend=VK_TRUE,.textureCompressionBC=r->levels!=0,.samplerAnisotropy=r->anisotropy};
    VkDeviceCreateInfo dc={TYPE(DEVICE_CREATE_INFO),.queueCreateInfoCount=1,.pQueueCreateInfos=&qc,
        .pEnabledFeatures=&features};
#if defined(SP_PS5) || defined(SP_IMPORT_TEST)
    const char *extension=VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME;
    PFN_vkEnumerateDeviceExtensionProperties enumerate=(PFN_vkEnumerateDeviceExtensionProperties)
        RESOLVE(r->instance,"vkEnumerateDeviceExtensionProperties");
    if (enumerate && enumerate(gpu,NULL,&count,NULL)==VK_SUCCESS && count) {
        VkExtensionProperties *ext=calloc(count,sizeof *ext);
        if (ext && enumerate(gpu,NULL,&count,ext)==VK_SUCCESS)
            for (uint32_t i=0;i<count;i++) if (!strcmp(ext[i].extensionName,extension)) {
                dc.enabledExtensionCount=1;
                dc.ppEnabledExtensionNames=&extension;
                r->import_host=VK_TRUE;
            }
        free(ext);
    }
#endif
#ifdef SP_HANGAR
    #include "../hangar/features.inc"
#endif
    CHECK(r->vkCreateDevice(gpu,&dc,NULL,&r->device));
    r->vkGetDeviceQueue(r->device,family,0,&r->queue);
    VkCommandPoolCreateInfo pc={TYPE(COMMAND_POOL_CREATE_INFO),.queueFamilyIndex=family,
        .flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
    CHECK(r->vkCreateCommandPool(r->device,&pc,NULL,&r->pool));
    VkCommandBufferAllocateInfo ca={TYPE(COMMAND_BUFFER_ALLOCATE_INFO),.commandPool=r->pool,
        .commandBufferCount=1};
    CHECK(r->vkAllocateCommandBuffers(r->device,&ca,&r->cmd));
    return 1;
}

#ifdef OF_ENABLE_RADV
int sp_device(sp_renderer *r,of_fsr_radv_device *out)
{
    if (!r || !out) return 0;
    *out=(of_fsr_radv_device){OF_FSR_VERSION,sizeof *out,r->instance,r->gpu,r->device,RESOLVE,r->family,0};
    return 1;
}
#endif

#if defined(LAB_BENCH9) || defined(LAB_SCENE68)
uint64_t sp_lab_bytes(const sp_renderer *r,int peak)
{
    return peak?r->peak_bytes:r->live_bytes;
}
#endif
static int allocate(sp_renderer *r,VkMemoryRequirements req,VkMemoryPropertyFlags flags,VkDeviceMemory *out)
{
    for (uint32_t i=0;i<r->memory.memoryTypeCount;++i) {
        if ((req.memoryTypeBits & (1u<<i)) &&
            (r->memory.memoryTypes[i].propertyFlags & flags)==flags) {
            VkMemoryAllocateInfo ai={TYPE(MEMORY_ALLOCATE_INFO),.allocationSize=req.size,.memoryTypeIndex=i};
#ifdef SP_HANGAR
            VkMemoryAllocateFlagsInfo flags_info={TYPE(MEMORY_ALLOCATE_FLAGS_INFO),
                .flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
            ai.pNext=&flags_info;
#endif
            CHECK(r->vkAllocateMemory(r->device,&ai,NULL,out));
#if defined(LAB_BENCH9) || defined(LAB_SCENE68)
            r->live_bytes+=ai.allocationSize;
            if (r->live_bytes>r->peak_bytes) r->peak_bytes=r->live_bytes;
            if (out==&r->staging.memory) r->staging_bytes=ai.allocationSize;
#endif
            return 1;
        }
    }
    FAIL("memory type");
}

static int buffer(sp_renderer *r,struct buffer *b,VkDeviceSize size,VkBufferUsageFlags usage,const void *src)
{
#ifdef SP_HANGAR
    if (usage & (VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT))
        usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                 VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
#endif
    VkBufferCreateInfo ci={TYPE(BUFFER_CREATE_INFO),.size=size,.usage=usage};
    CHECK(r->vkCreateBuffer(r->device,&ci,NULL,&b->handle));
    VkMemoryRequirements req;
    r->vkGetBufferMemoryRequirements(r->device,b->handle,&req);
    if (!allocate(r,req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&b->memory)) return 0;
    CHECK(r->vkBindBufferMemory(r->device,b->handle,b->memory,0));
    CHECK(r->vkMapMemory(r->device,b->memory,0,size,0,&b->map));
    if (src) {
        memcpy(b->map,src,size);
        r->vkUnmapMemory(r->device,b->memory);
        b->map=NULL;
    }
    return 1;
}

static int image(sp_renderer *r,struct image *im,VkExtent2D size,uint32_t layers,VkFormat format,VkImageUsageFlags usage)
{
    /* Sampleable render attachments are single-level 2D views. Only material
     * arrays have the scene's complete mip chain. */
    int array=(usage & VK_IMAGE_USAGE_SAMPLED_BIT) && !(usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
    unsigned levels=array && r->levels ? r->levels : 1;
    VkImageCreateInfo ci={TYPE(IMAGE_CREATE_INFO),.imageType=VK_IMAGE_TYPE_2D,.format=format,
        .extent={size.width,size.height,1},.mipLevels=levels,.arrayLayers=layers,.samples=VK_SAMPLE_COUNT_1_BIT,
        .tiling=VK_IMAGE_TILING_OPTIMAL,.usage=usage};
    CHECK(r->vkCreateImage(r->device,&ci,NULL,&im->handle));
    VkMemoryRequirements req;
    r->vkGetImageMemoryRequirements(r->device,im->handle,&req);
    if (!allocate(r,req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&im->memory)) return 0;
    CHECK(r->vkBindImageMemory(r->device,im->handle,im->memory,0));
    VkImageViewCreateInfo vi={TYPE(IMAGE_VIEW_CREATE_INFO),.image=im->handle,.format=format,
        .viewType=array?VK_IMAGE_VIEW_TYPE_2D_ARRAY:VK_IMAGE_VIEW_TYPE_2D,
        .subresourceRange={im==&r->depth?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT,0,levels,0,layers}};
    CHECK(r->vkCreateImageView(r->device,&vi,NULL,&im->view));
    return 1;
}

static int begin(sp_renderer *r)
{
    CHECK(r->vkResetCommandBuffer(r->cmd,0));
    VkCommandBufferBeginInfo bi={TYPE(COMMAND_BUFFER_BEGIN_INFO),.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    CHECK(r->vkBeginCommandBuffer(r->cmd,&bi));
    return 1;
}

static int submit(sp_renderer *r)
{
    CHECK(r->vkEndCommandBuffer(r->cmd));
    VkSubmitInfo si={TYPE(SUBMIT_INFO),.commandBufferCount=1,.pCommandBuffers=&r->cmd};
    CHECK(r->vkQueueSubmit(r->queue,1,&si,VK_NULL_HANDLE));
    CHECK(r->vkQueueWaitIdle(r->queue));
    return 1;
}

static void free_buffer(sp_renderer *r,struct buffer *b);

#ifdef SP_HANGAR
static void free_buffer(sp_renderer *,struct buffer *);
#include "../hangar/rt.inc"
#endif

static int upload_map(sp_renderer *r,const sp_scene *s,unsigned map)
{
    VkExtent2D dim={s->side,s->side};
    unsigned count=r->levels ? r->levels : 1;
    VkBufferImageCopy regions[11];
    VkDeviceSize size=0;
    for (unsigned i=0;i<count;i++) {
        unsigned side=s->side>>i, blocks=(side+3)/4;
        regions[i]=(VkBufferImageCopy){.bufferOffset=size,
            .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,i,0,s->layers},
            .imageExtent={side,side,1}};
        size+=s->layers*(r->levels ? 16ull*blocks*blocks : 4ull*side*side);
    }
    VkFormat format=!r->levels ? VK_FORMAT_R8G8B8A8_SRGB :
        map ? VK_FORMAT_BC7_UNORM_BLOCK : VK_FORMAT_BC7_SRGB_BLOCK;
    if (!buffer(r,&r->staging,size,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,s->pixels+size*map) ||
        !image(r,&r->texture[map],dim,s->layers,format,
            VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT) || !begin(r)) return 0;
    VkImageMemoryBarrier barrier={TYPE(IMAGE_MEMORY_BARRIER),.image=r->texture[map].handle,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,count,0,s->layers},
        .newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT};
    r->vkCmdPipelineBarrier(r->cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
        0,0,NULL,0,NULL,1,&barrier);
    r->vkCmdCopyBufferToImage(r->cmd,r->staging.handle,barrier.image,barrier.newLayout,count,regions);
    barrier.oldLayout=barrier.newLayout;
    barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    r->vkCmdPipelineBarrier(r->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0,0,NULL,0,NULL,1,&barrier);
    if (!submit(r)) return 0;
    free_buffer(r,&r->staging);
#if defined(LAB_BENCH9) || defined(LAB_SCENE68)
    r->live_bytes-=r->staging_bytes;
    r->staging_bytes=0;
#endif
    r->staging=(struct buffer){0};
    return 1;
}

static int upload(sp_renderer *r,const sp_scene *s)
{
    for (unsigned i=0;i<(r->levels?3u:1u);i++) if (!upload_map(r,s,i)) return 0;
    return buffer(r,&r->vertices,36ull*s->vertex_count,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,s->vertices) &&
        buffer(r,&r->indices,4ull*s->index_count,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,s->indices) &&
#ifdef LAB_SCENE68
        1;
#else
        buffer(r,&r->pixels,4ull*r->extent.width*r->extent.height,VK_BUFFER_USAGE_TRANSFER_DST_BIT,NULL);
#endif
}

/* Two extruded rotors. Each angular sector has a hub, rim and optional
 * spoke. Alternate openings of the front rotor contain one glass sheet. */
enum { SEGMENTS=32, SOLIDS=2*SEGMENTS+SEGMENTS/4, OPAQUE=6*SOLIDS,
       GLASS=3*SEGMENTS/8, QUADS=2*OPAQUE+GLASS };
struct rotor_data { float vertices[QUADS][4][9]; uint32_t indices[QUADS][6]; };

static void sector(struct rotor_data *m,unsigned *q,unsigned s,float lo,float hi,
                   float thickness,float layer)
{
    const unsigned order[]={0,1,2,2,1,3};
    /* Corner bits select radius, angle and depth, respectively. */
    const unsigned faces[][4]={{0,1,2,3},{4,5,6,7},{0,2,4,6},{1,3,5,7},
                               {0,1,4,5},{2,3,6,7}};
    for (unsigned f=0;f<(thickness?6u:1u);f++,(*q)++) {
        for (unsigned k=0;k<6;k++) m->indices[*q][k]=4*(*q)+order[k];
        for (unsigned j=0;j<4;j++) {
            unsigned corner=faces[f][j];
            float radius=corner&1?hi:lo;
            float angle=(float)((s+((corner>>1)&1))%SEGMENTS)*(6.2831853f/SEGMENTS);
            float *v=m->vertices[*q][j];
            v[0]=radius*cosf(angle);
            v[1]=radius*sinf(angle);
            v[2]=corner&4?thickness:-thickness;
            v[3+(f/2+2)%3]=f%2?1.f:-1.f;
            v[6]=radius;
            v[7]=(float)s;
            v[8]=layer;
        }
    }
}

static int rotor_mesh(sp_renderer *r)
{
    struct rotor_data *m=calloc(1,sizeof *m);
    if (!m) FAIL("rotor allocation");
    unsigned q=0;
    for (unsigned i=0;i<2;i++) {
        float layer=i?-2.f:-1.f;
        for (unsigned s=0;s<SEGMENTS;s++) {
            sector(m,&q,s,0,.36f,.30f,layer);
            sector(m,&q,s,.95f,1.20f,.18f,layer);
            if (!(s%4)) sector(m,&q,s,.36f,.95f,.11f,layer);
        }
    }
    for (unsigned s=0;s<SEGMENTS;s++)
        if (s%8>=1 && s%8<=3) sector(m,&q,s,.36f,.95f,0,-3.f);
    int ok=buffer(r,&r->rotors,sizeof m->vertices,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,m->vertices) &&
           buffer(r,&r->faces,sizeof m->indices,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,m->indices);
    free(m);
    return ok;
}

#ifdef LAB_SCENE76
enum { SP_COLORS=1, SP_COLOR_BYTES=4 };
#elif defined(LAB_SCENE68)
enum { SP_COLORS=1, SP_COLOR_BYTES=8 };
#else
enum { SP_COLORS=8, SP_COLOR_BYTES=4 };
#endif

#ifdef LAB_ASYNC69
#include "linear69.inc"
#endif

static int targets(sp_renderer *r)
{
    VkFormat color=SP_COLOR_BYTES==8?VK_FORMAT_R16G16B16A16_SFLOAT:VK_FORMAT_B8G8R8A8_SRGB, depth=VK_FORMAT_D32_SFLOAT;
#ifdef LAB_SCENE76
    color=VK_FORMAT_R8G8B8A8_SRGB;
#endif
#ifdef LAB_ASYNC69
    if (!linear69(r,&r->color,0) || !linear69(r,&r->inputs[0],1) ||
#else
    if (!image(r,&r->color,r->extent,1,color,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT) ||
#endif
        !image(r,&r->depth,r->extent,1,depth,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)) return 0;
    const VkFormat formats[]={VK_FORMAT_R32G32B32A32_SFLOAT,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R32G32_SFLOAT,
        VK_FORMAT_R32_SFLOAT,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R16G16B16A16_SFLOAT,VK_FORMAT_R32G32B32A32_SFLOAT};
    VkAttachmentDescription attachments[9]={
        {.format=color,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,
         .storeOp=VK_ATTACHMENT_STORE_OP_STORE,.finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL},
        {.format=depth,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,
         .storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
    VkAttachmentReference c[8]={{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}};
    VkImageView views[9]={r->color.view,r->depth.view};
    for (unsigned i=0;i+1<SP_COLORS;i++) {
        int storage=i==0 || i>=5;
#ifdef SP_COMPACT_STABLE
        storage|=i==3;
#endif
        VkImageUsageFlags extra=0;
#ifdef SP_EMBEDDED
        if (i==1 || i==2) extra=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
#endif
        if (!image(r,&r->inputs[i],r->extent,1,formats[i],
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
                   extra | (storage ? VK_IMAGE_USAGE_STORAGE_BIT : 0))) return 0;
        attachments[i+2]=attachments[0];
        attachments[i+2].format=formats[i];
        attachments[i+2].finalLayout=VK_IMAGE_LAYOUT_GENERAL;
        c[i+1]=(VkAttachmentReference){i+2,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        views[i+2]=r->inputs[i].view;
    }
    VkAttachmentReference d={1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription pass={.colorAttachmentCount=SP_COLORS,.pColorAttachments=c,.pDepthStencilAttachment=&d};
    VkSubpassDependency dep={.srcSubpass=0,.dstSubpass=VK_SUBPASS_EXTERNAL,
        .srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        .srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT|VK_ACCESS_SHADER_READ_BIT};
#ifdef LAB_ASYNC69
    attachments[0].finalLayout=VK_IMAGE_LAYOUT_GENERAL;
    dep.dstStageMask=VK_PIPELINE_STAGE_HOST_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    dep.dstAccessMask=VK_ACCESS_HOST_READ_BIT|VK_ACCESS_SHADER_READ_BIT;
#endif
    VkRenderPassCreateInfo pi={TYPE(RENDER_PASS_CREATE_INFO),.attachmentCount=SP_COLORS+1,.pAttachments=attachments,
        .subpassCount=1,.pSubpasses=&pass,.dependencyCount=1,.pDependencies=&dep};
    CHECK(r->vkCreateRenderPass(r->device,&pi,NULL,&r->pass));
    VkFramebufferCreateInfo fi={TYPE(FRAMEBUFFER_CREATE_INFO),.renderPass=r->pass,
        .attachmentCount=SP_COLORS+1,.pAttachments=views,.width=r->extent.width,.height=r->extent.height,.layers=1};
    CHECK(r->vkCreateFramebuffer(r->device,&fi,NULL,&r->frame));
#ifdef LAB_ASYNC69
    views[0]=r->inputs[0].view;
    CHECK(r->vkCreateFramebuffer(r->device,&fi,NULL,&r->second69));
#endif
#ifdef SP_EMBEDDED
    if (!image(r,&r->previous,r->extent,1,formats[1],VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|
               VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT)) return 0;
    VkMemoryRequirements req;
    r->vkGetImageMemoryRequirements(r->device,r->previous.handle,&req);
    r->extra_bytes=req.size;
    views[3]=r->previous.view;
    CHECK(r->vkCreateFramebuffer(r->device,&fi,NULL,&r->alternate));
#endif
    return 1;
}

static int descriptors(sp_renderer *r)
{
    VkSamplerCreateInfo si={TYPE(SAMPLER_CREATE_INFO),.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,
        .anisotropyEnable=r->anisotropy,.maxAnisotropy=4.f,
        .mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR,.maxLod=r->levels ? r->levels-1.f : 0};
    CHECK(r->vkCreateSampler(r->device,&si,NULL,&r->sampler));
    VkDescriptorType type=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    VkDescriptorSetLayoutBinding binding={0,type,3,VK_SHADER_STAGE_FRAGMENT_BIT,NULL};
    VkDescriptorSetLayoutCreateInfo li={TYPE(DESCRIPTOR_SET_LAYOUT_CREATE_INFO),.bindingCount=1,.pBindings=&binding};
#ifdef SP_HANGAR
    VkDescriptorSetLayoutBinding bindings[]={binding,
        {1,VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL},
        {2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,NULL},
        {3,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL},
        {4,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL}};
    li.bindingCount=5;
    li.pBindings=bindings;
#endif
    CHECK(r->vkCreateDescriptorSetLayout(r->device,&li,NULL,&r->layout));
    VkDescriptorPoolSize size={type,3};
    VkDescriptorPoolCreateInfo pi={TYPE(DESCRIPTOR_POOL_CREATE_INFO),.maxSets=1,.poolSizeCount=1,.pPoolSizes=&size};
#ifdef SP_HANGAR
    VkDescriptorPoolSize sizes[]={size,{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,3}};
    pi.poolSizeCount=3;
    pi.pPoolSizes=sizes;
#endif
    CHECK(r->vkCreateDescriptorPool(r->device,&pi,NULL,&r->descriptors));
    VkDescriptorSetAllocateInfo ai={TYPE(DESCRIPTOR_SET_ALLOCATE_INFO),.descriptorPool=r->descriptors,
        .descriptorSetCount=1,.pSetLayouts=&r->layout};
    CHECK(r->vkAllocateDescriptorSets(r->device,&ai,&r->set));
    VkDescriptorImageInfo image_info[3];
    for (unsigned i=0;i<3;i++)
        image_info[i]=(VkDescriptorImageInfo){r->sampler,r->texture[r->levels ? i : 0].view,
                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write={TYPE(WRITE_DESCRIPTOR_SET),.dstSet=r->set,.descriptorCount=3,
        .descriptorType=type,.pImageInfo=image_info};
    r->vkUpdateDescriptorSets(r->device,1,&write,0,NULL);
    VkPushConstantRange range={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,128};
    VkPipelineLayoutCreateInfo layout={TYPE(PIPELINE_LAYOUT_CREATE_INFO),.setLayoutCount=1,
        .pSetLayouts=&r->layout,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
    CHECK(r->vkCreatePipelineLayout(r->device,&layout,NULL,&r->pipeline_layout));
    return 1;
}

static int pipeline(sp_renderer *r)
{
    VkShaderModuleCreateInfo shaders[]={
        {TYPE(SHADER_MODULE_CREATE_INFO),.codeSize=sizeof(sp_vert),.pCode=sp_vert},
        {TYPE(SHADER_MODULE_CREATE_INFO),.codeSize=sizeof(sp_frag),.pCode=sp_frag}};
    VkPipelineShaderStageCreateInfo stages[2];
    for (int i=0;i<2;++i) {
        CHECK(r->vkCreateShaderModule(r->device,&shaders[i],NULL,&r->modules[i]));
        stages[i]=(VkPipelineShaderStageCreateInfo){TYPE(PIPELINE_SHADER_STAGE_CREATE_INFO),.pName="main",
            .module=r->modules[i],.stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT};
    }
    VkVertexInputBindingDescription binding={0,36,VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attrs[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},
        {1,0,VK_FORMAT_R32G32B32_SFLOAT,12},{2,0,VK_FORMAT_R32G32B32_SFLOAT,24}};
    VkPipelineVertexInputStateCreateInfo vi={TYPE(PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO),
        .vertexBindingDescriptionCount=1,.pVertexBindingDescriptions=&binding,
        .vertexAttributeDescriptionCount=3,.pVertexAttributeDescriptions=attrs};
    VkPipelineInputAssemblyStateCreateInfo ia={TYPE(PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO),
        .topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dsizes={TYPE(PIPELINE_DYNAMIC_STATE_CREATE_INFO),
        .dynamicStateCount=2,.pDynamicStates=states};
    VkPipelineViewportStateCreateInfo vs={TYPE(PIPELINE_VIEWPORT_STATE_CREATE_INFO),
        .viewportCount=1,.scissorCount=1};
    VkPipelineRasterizationStateCreateInfo rs={TYPE(PIPELINE_RASTERIZATION_STATE_CREATE_INFO),.lineWidth=1};
    VkPipelineMultisampleStateCreateInfo ms={TYPE(PIPELINE_MULTISAMPLE_STATE_CREATE_INFO),
        .rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
    VkPipelineDepthStencilStateCreateInfo ds={TYPE(PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO),
        .depthTestEnable=VK_TRUE,.depthWriteEnable=VK_TRUE,.depthCompareOp=VK_COMPARE_OP_LESS};
    VkPipelineColorBlendAttachmentState state[8];
    for (unsigned i=0;i<8;++i) state[i]=(VkPipelineColorBlendAttachmentState){.colorWriteMask=15};
    VkPipelineColorBlendStateCreateInfo blend={TYPE(PIPELINE_COLOR_BLEND_STATE_CREATE_INFO),
        .attachmentCount=SP_COLORS,.pAttachments=state};
    VkGraphicsPipelineCreateInfo pi={TYPE(GRAPHICS_PIPELINE_CREATE_INFO),.stageCount=2,.pStages=stages,
        .pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vs,.pRasterizationState=&rs,
        .pMultisampleState=&ms,.pDepthStencilState=&ds,.pColorBlendState=&blend,
        .layout=r->pipeline_layout,.renderPass=r->pass,.pDynamicState=&dsizes};
    CHECK(r->vkCreateGraphicsPipelines(r->device,VK_NULL_HANDLE,1,&pi,NULL,&r->pipeline));
    /* Preserve the layer below the front object, replacing only opacity. */
    state[6].colorWriteMask=0;
    state[7].colorWriteMask=VK_COLOR_COMPONENT_A_BIT;
    CHECK(r->vkCreateGraphicsPipelines(r->device,VK_NULL_HANDLE,1,&pi,NULL,&r->foreground));
    if (r->blend) {
        /* Tint both RGB targets in linear light. One foreground sheet
         * supplies motion and device depth at its covered pixels. */
        for (unsigned i=0;i<2;i++) state[i]=(VkPipelineColorBlendAttachmentState){
            .blendEnable=VK_TRUE,.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA,
            .dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            .srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE,
            .dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,.colorWriteMask=15};
        ds.depthWriteEnable=VK_FALSE;
        CHECK(r->vkCreateGraphicsPipelines(r->device,VK_NULL_HANDLE,1,&pi,NULL,&r->glass));
    }
    return 1;
}

static void free_buffer(sp_renderer *r,struct buffer *b)
{
    if (b->map) r->vkUnmapMemory(r->device,b->memory);
    r->vkDestroyBuffer(r->device,b->handle,NULL);
    r->vkFreeMemory(r->device,b->memory,NULL);
}

void sp_destroy(sp_renderer *r)
{
    if (!r) return;
    VkDevice d=r->device;
    if (d) {
        r->vkDeviceWaitIdle(d);
        r->vkDestroyCommandPool(d,r->pool,NULL);
        r->vkDestroyPipeline(d,r->glass,NULL);
        r->vkDestroyPipeline(d,r->foreground,NULL);
        r->vkDestroyPipeline(d,r->pipeline,NULL);
        for (unsigned i=0;i<2;++i) r->vkDestroyShaderModule(d,r->modules[i],NULL);
        r->vkDestroyPipelineLayout(d,r->pipeline_layout,NULL);
        r->vkDestroyDescriptorPool(d,r->descriptors,NULL);
        r->vkDestroyDescriptorSetLayout(d,r->layout,NULL);
        r->vkDestroySampler(d,r->sampler,NULL);
#ifdef SP_EMBEDDED
        r->vkDestroyFramebuffer(d,r->alternate,NULL);
        r->vkDestroyImageView(d,r->previous.view,NULL);
        r->vkDestroyImage(d,r->previous.handle,NULL);
        r->vkFreeMemory(d,r->previous.memory,NULL);
#endif
#ifdef LAB_ASYNC69
        r->vkDestroyFramebuffer(d,r->second69,NULL);
#endif
        r->vkDestroyFramebuffer(d,r->frame,NULL);
        r->vkDestroyRenderPass(d,r->pass,NULL);
        struct image *images[]={&r->texture[0],&r->texture[1],&r->texture[2],
            &r->color,&r->depth,&r->inputs[0],&r->inputs[1],&r->inputs[2],
            &r->inputs[3],&r->inputs[4],&r->inputs[5],&r->inputs[6]};
        for (unsigned i=0;i<sizeof images/sizeof images[0];++i) {
            r->vkDestroyImageView(d,images[i]->view,NULL);
            r->vkDestroyImage(d,images[i]->handle,NULL);
            r->vkFreeMemory(d,images[i]->memory,NULL);
        }
#ifdef SP_HANGAR
        hg_cleanup(r);
#endif
        free_buffer(r,&r->vertices);
        free_buffer(r,&r->rotors);
        free_buffer(r,&r->faces);
        free_buffer(r,&r->indices);
        free_buffer(r,&r->pixels);
        free_buffer(r,&r->staging);
        r->vkDestroyDevice(d,NULL);
    }
    if (r->instance && r->vkDestroyInstance) r->vkDestroyInstance(r->instance,NULL);
    free(r);
}

sp_renderer *sp_create(const sp_scene *s,unsigned width,unsigned height,const char **error)
{
    *error="invalid scene or extent";
    if (!s || !s->vertices || !s->indices || !s->pixels || !s->index_count || !s->vertex_count ||
        !s->side || s->side>4096 || !s->layers || s->layers>256 ||
#ifdef SP_HANGAR
        (!s->tracks || s->levels!=10 || s->side!=512) ||
#else
        (s->levels && (s->levels!=11 || s->side!=1024)) ||
#endif
        !width || !height || width>4096 || height>4096) return NULL;
    sp_renderer *r=calloc(1,sizeof(*r));
    if (!r) { *error="renderer allocation"; return NULL; }
    r->levels=s->levels;
    r->capacity=r->extent=(VkExtent2D){width,height};
    r->count=s->index_count;
    memcpy(r->poses,s->cameras,sizeof r->poses);
    if (!setup(r) || !upload(r,s) || !rotor_mesh(r) || !targets(r) || !descriptors(r) ||
#ifdef SP_HANGAR
        !hg_init(r,s) ||
#endif
        !pipeline(r)) {
        *error=r->error;
        sp_destroy(r);
        return NULL;
    }
    *error=NULL;
    return r;
}

int sp_resize(sp_renderer *r,unsigned w,unsigned h)
{
    if (!r || !w || !h || w>r->capacity.width || h>r->capacity.height) return 0;
    r->extent=(VkExtent2D){w,h};
    return 1;
}

int sp_import_supported(const sp_renderer *r)
{
    return r && r->import_host;
}

int sp_glass(const sp_renderer *r)
{
    return r && r->blend;
}

void sp_objects(sp_renderer *r,int enabled,unsigned pose,float seconds,float previous_seconds)
{
    r->objects=enabled && pose<6;
    r->pose=pose;
    r->times[0]=seconds;
    r->times[1]=previous_seconds;
}

/* Compose each sample with its own model transform so both camera motion
 * and object rotation/translation contribute to the unjittered velocity. */
static void rotor_matrix(const float *p,unsigned i,float t,const float *vp,float out[16])
{
    float d=i?2.8f:2.f, size=d*.059f;
    float shift=d*(i?.058f-.40f*sinf(2.1f*t):-.058f+.34f*sinf(1.6f*t));
    float yaw=i?-.51f-.25f*sinf(t):.41f+.31f*sinf(t);
    float spin=t*(i?-2.3f:1.8f), u=cosf(spin), v=sinf(spin);
    float c=cosf(yaw)*size, s=sinf(yaw)*size;
    float x=p[0]+p[3]*d-p[5]*shift;
    float y=p[1]+p[4]*d+d*(i?-.026f:.026f);
    float z=p[2]+p[5]*d+p[3]*shift;
    for (unsigned k=0;k<4;k++) {
        float right=-p[5]*vp[k]+p[3]*vp[8+k];
        float back=-p[3]*vp[k]-p[5]*vp[8+k];
        float across=right*c-back*s, up=vp[4+k]*size;
        out[k]=across*u+up*v;
        out[4+k]=up*u-across*v;
        out[8+k]=right*s+back*c;
        out[12+k]=x*vp[k]+y*vp[4+k]+z*vp[8+k]+vp[12+k];
    }
}

const uint32_t *sp_draw(sp_renderer *r,const float vp[16],const char **error)
{
    return sp_draw_inputs(r,vp,vp,0,0,NULL,error);
}

static int draw(sp_renderer *r,const float vp[16],const float previous[16],
                float jitter_x,float jitter_y,sp_inputs *out,int readback,VkBuffer final,const char **error)
{
    *error="invalid draw";
    if (out) *out=(sp_inputs){0};
    if (!r || !vp || !previous || (!out && !readback && !final
#ifdef LAB_ASYNC69
        && r->slot69>1
#endif
        ) ||
        !(jitter_x>=-.5f && jitter_x<=.5f && jitter_y>=-.5f && jitter_y<=.5f)) return 0;
    if (!begin(r)) { *error=r->error; return 0; }
#ifdef SP_HANGAR
    if (r->profile) hg_build(r,r->groups);
#endif
    VkClearValue clear[]={{.color={{0.35f,0.59f,0.89f,1}}},{.depthStencil={1,0}},
        {.color={{0.35f,0.59f,0.89f,1}}},{.color={{1,0,0,0}}},{.color={{0,0,0,0}}},
        {.color={{0,0,0,0}}},{.color={{0,0,0,0}}},{.color={{.35f,.59f,.89f,0}}},
        {.color={{0,0,1,0}}}};
    VkRenderPassBeginInfo bi={TYPE(RENDER_PASS_BEGIN_INFO),.renderPass=r->pass,.framebuffer=r->frame,
        .renderArea={.extent=r->extent},.clearValueCount=SP_COLORS+1,.pClearValues=clear};
#ifdef LAB_ASYNC69
    if (r->slot69) bi.framebuffer=r->second69;
#endif
    r->vkCmdBeginRenderPass(r->cmd,&bi,VK_SUBPASS_CONTENTS_INLINE);
    r->vkCmdBindPipeline(r->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->pipeline);
    VkViewport viewport={0,0,(float)r->extent.width,(float)r->extent.height,0,1};
    r->vkCmdSetViewport(r->cmd,0,1,&viewport);
    r->vkCmdSetScissor(r->cmd,0,1,&bi.renderArea);
    r->vkCmdBindDescriptorSets(r->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->pipeline_layout,0,1,&r->set,0,NULL);
    float camera[32];
    memcpy(camera,vp,16*sizeof(float));
    for (unsigned i=0;i<4;i++) {
        camera[16+i]=previous[4*i];
        camera[20+i]=previous[4*i+1];
        camera[24+i]=previous[4*i+3];
    }
    camera[28]=jitter_x;
    camera[29]=jitter_y;
    camera[30]=(float)r->extent.width;
    camera[31]=(float)r->extent.height;
    r->vkCmdPushConstants(r->cmd,r->pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                          0,sizeof camera,camera);
    VkDeviceSize offset=0;
    r->vkCmdBindVertexBuffers(r->cmd,0,1,&r->vertices.handle,&offset);
    r->vkCmdBindIndexBuffer(r->cmd,r->indices.handle,0,VK_INDEX_TYPE_UINT32);
#ifdef SP_HANGAR
    for (unsigned i=0;i<r->groups;i++)
        r->vkCmdDrawIndexed(r->cmd,r->counts[i],1,r->first[i],0,i);
#else
    r->vkCmdDrawIndexed(r->cmd,r->count,1,0,0,0);
#endif
    if (r->objects) {
        r->vkCmdBindVertexBuffers(r->cmd,0,1,&r->rotors.handle,&offset);
        r->vkCmdBindIndexBuffer(r->cmd,r->faces.handle,0,VK_INDEX_TYPE_UINT32);
        const unsigned order[]={1,0,2};
        for (unsigned j=0;j<2u+r->blend;j++) {
            unsigned draw=order[j];
            unsigned i=draw%2;
            if (draw==0) r->vkCmdBindPipeline(r->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->foreground);
            if (draw==2) r->vkCmdBindPipeline(r->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->glass);
            float prev[16];
            rotor_matrix(r->poses[r->pose],i,r->times[0],vp,camera);
            rotor_matrix(r->poses[r->pose],i,r->times[1],previous,prev);
            for (unsigned k=0;k<4;k++) {
                camera[16+k]=prev[4*k];
                camera[20+k]=prev[4*k+1];
                camera[24+k]=prev[4*k+3];
            }
            r->vkCmdPushConstants(r->cmd,r->pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                                  0,sizeof camera,camera);
            r->vkCmdDrawIndexed(r->cmd,6*(draw==2?GLASS:OPAQUE),1,6*draw*OPAQUE,0,0);
        }
    }
    r->vkCmdEndRenderPass(r->cmd);
#ifdef LAB_ASYNC69
    if (!readback && !out && !final) return r->vkEndCommandBuffer(r->cmd)==VK_SUCCESS;
#endif
#ifdef LAB_LIVE41
    if (final) return 1; /* sp_record_live appends the transfer before ending cmd. */
#endif
    if (readback || final) {
        VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
            .imageExtent={r->extent.width,r->extent.height,1}};
        r->vkCmdCopyImageToBuffer(r->cmd,r->color.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                  final?final:r->pixels.handle,1,&region);
        VkMemoryBarrier barrier={TYPE(MEMORY_BARRIER),.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask=VK_ACCESS_HOST_READ_BIT|(final?VK_ACCESS_SHADER_READ_BIT:0)};
        r->vkCmdPipelineBarrier(r->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_HOST_BIT|(final?VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT:0),
            0,1,&barrier,0,NULL,0,NULL);
        if (final) {
            if (r->vkEndCommandBuffer(r->cmd)) { *error="final color commands"; return 0; }
            *error=NULL;
            return 1;
        }
    }
#ifdef SP_EMBEDDED
    if (out && !readback) {
        if (r->vkEndCommandBuffer(r->cmd)) { *error="scene commands"; return 0; }
    } else
#endif
    if (!submit(r)) { *error=r->error; return 0; }
    if (out) *out=(sp_inputs){r->inputs[0].handle,r->inputs[1].handle,r->inputs[2].handle,
        r->inputs[3].handle,r->inputs[4].handle,r->inputs[5].view,r->inputs[6].view,r->inputs[0].view,
#ifdef SP_COMPACT_STABLE
        r->inputs[3].view,
#ifdef SP_EMBEDDED
        r->inputs[1].view,r->inputs[2].view,r->previous.view,r->extra_bytes,readback?VK_NULL_HANDLE:r->cmd,
#endif
#endif
    };
#ifdef SP_EMBEDDED
    if (out) {
        struct image swap=r->previous;
        r->previous=r->inputs[1];
        r->inputs[1]=swap;
        VkFramebuffer old=r->frame;
        r->frame=r->alternate;
        r->alternate=old;
    }
#endif
    *error=NULL;
    return 1;
}

const uint32_t *sp_draw_inputs(sp_renderer *r,const float vp[16],const float previous[16],
                               float jitter_x,float jitter_y,sp_inputs *out,const char **error)
{
    return draw(r,vp,previous,jitter_x,jitter_y,out,1,VK_NULL_HANDLE,error) ? r->pixels.map : NULL;
}

int sp_draw_gpu(sp_renderer *r,const float vp[16],const float previous[16],
                float jitter_x,float jitter_y,sp_inputs *out,const char **error)
{
    return draw(r,vp,previous,jitter_x,jitter_y,out,0,VK_NULL_HANDLE,error);
}

#ifdef LAB_VIEWER
#ifdef LAB_ASYNC69
VkCommandBuffer sp_record_direct(sp_renderer *r,const float vp[16],unsigned slot,const char **error)
{
    if (!r || slot>1) return VK_NULL_HANDLE;
    r->slot69=slot;
    return draw(r,vp,vp,0,0,NULL,0,VK_NULL_HANDLE,error)?r->cmd:VK_NULL_HANDLE;
}
#elif defined(LAB_LIVE41)
VkCommandBuffer sp_record_live(sp_renderer *r,const float vp[16],
                               const struct final_surface *dst,const char **error)
{
    *error="live final color";
    if (!r || !ngp_usable(dst,r->device) ||
        !draw(r,vp,vp,0,0,NULL,0,dst->resource->buffer,error)) return VK_NULL_HANDLE;
    const ogm_adapter adapter={r->device,r->vkCmdCopyImageToBuffer,r->vkCmdPipelineBarrier};
    const ogm_image color={r->device,r->color.handle,{r->extent.width,r->extent.height,1},
        VK_FORMAT_B8G8R8A8_SRGB,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_SAMPLE_COUNT_1_BIT,dst->session,dst->sequence};
    if (!ogm_publish(&adapter,r->cmd,&color,dst) || r->vkEndCommandBuffer(r->cmd)) {
        *error="live final transfer";
        return VK_NULL_HANDLE;
    }
    *error=NULL;
    return r->cmd;
}
#else
VkCommandBuffer sp_record_final(sp_renderer *r,const float vp[16],VkBuffer dst,
                                VkDeviceSize bytes,const char **error)
{
    if (!r || !dst || bytes<(VkDeviceSize)r->extent.width*r->extent.height*SP_COLOR_BYTES) {
        *error="final color destination";
        return VK_NULL_HANDLE;
    }
    return draw(r,vp,vp,0,0,NULL,0,dst,error)?r->cmd:VK_NULL_HANDLE;
}
#endif
#endif

#ifdef SP_RENDER_TEST
/* Copy a single pixel per attachment over the no-longer-needed SDR readback. */
const float *sp_read_inputs(sp_renderer *r, unsigned x, unsigned y)
{
    if (!begin(r)) return NULL;
    for (unsigned i=0;i<7;i++) {
        VkBufferImageCopy region={.bufferOffset=16*i,
            .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
            .imageOffset={(int)x,(int)y,0},.imageExtent={1,1,1}};
        r->vkCmdCopyImageToBuffer(r->cmd,r->inputs[i].handle,VK_IMAGE_LAYOUT_GENERAL,
                                  r->pixels.handle,1,&region);
    }
    VkMemoryBarrier barrier={TYPE(MEMORY_BARRIER),.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    r->vkCmdPipelineBarrier(r->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                            0,1,&barrier,0,NULL,0,NULL);
    return submit(r)?r->pixels.map:NULL;
}
#endif
