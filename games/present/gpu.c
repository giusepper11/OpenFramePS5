#define VK_NO_PROTOTYPES
#include "gpu.h"
#ifdef LAB_LIVE41
#include "ogm/ogm.h"
#endif
#if defined(LAB_OGM40) && defined(LAB_NGP)
#include "ogm/ogm.h"
static ogm_adapter adapter40;
static struct radv_resource final40;
static PFN_vkCmdCopyBufferToImage upload40;
#endif
#ifdef LAB_BRIDGE
#include "bridge.h"
#include <string.h>
#endif
#include "import_slot.h"
#include "lab_blend.h"
#ifdef LAB_NGP
#include "ngp.h"
#ifdef LAB_AGC_V2
#include "native_graph/timing.h"
#endif
#if defined(LAB_CAPTURE23) || defined(LAB_DISPLAY25)
#include <openframe/generation_vulkan.h>
#endif
#ifdef LAB_GPU19
#include <openframe/interpolation.h>
#endif
#include "lab_summary.h"
#endif
#ifdef LAB_VIEWER
#include "viewer.h"
#else
#include "lab_orbit.h"
#include "lab_coast.h"
#endif
#include <pthread.h>
#if defined(LAB_GPU7) && defined(BR_PRODUCER)
static VkResult clock_result, pipeline_result;
#ifndef LAB_RENDERER8
static unsigned char clock_page[16384] __attribute__((aligned(16384)));
#endif
#endif

#ifdef LAB_HOST
extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance,const char *);
#define RESOLVE vkGetInstanceProcAddr
#else
extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance,const char *);
#define RESOLVE vk_icdGetInstanceProcAddr
#endif

#define COMMANDS(F) F(GetDeviceQueue) F(CreateCommandPool) F(AllocateCommandBuffers) \
    F(ResetCommandBuffer) F(BeginCommandBuffer) F(CmdBindDescriptorSets) F(CmdBindPipeline) \
    F(CmdDispatch) F(CmdPipelineBarrier) F(EndCommandBuffer) F(CreateFence) F(ResetFences) \
    F(QueueSubmit) F(WaitForFences) F(DestroyFence) F(DestroyCommandPool) F(DestroyDevice) \
    F(FlushMappedMemoryRanges) F(MapMemory) F(UnmapMemory) F(InvalidateMappedMemoryRanges) F(CmdUpdateBuffer) F(GetMemoryHostPointerPropertiesEXT)

/* Separate command pools and fences. Only queue submission is externally synchronized. */
static pthread_mutex_t queue_lock=PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkFence fence;
} stream;

static struct {
    VkInstance instance;
    PFN_vkDestroyInstance DestroyInstance;
    struct radv_context c;
    VkQueue queue;
    stream presenter,producer;
    struct radv_pass pass,scene[SCENES];
    struct radv_resource clock;
    struct radv_resource history[2], outputs[4];
#ifdef LAB_NGP
    struct final_surface final[2];
    uint64_t session;
    struct radv_resource stats;
    struct radv_pass summary;
#ifdef LAB_UHD31
    struct radv_resource uhd[2];
    struct radv_pass expand[2];
#endif
#ifdef LAB_X2_28
    struct radv_pass correction[3];
    unsigned mode;
#endif
    uint32_t *report;
#endif
    void *mapped[2];
#ifdef LAB_IMPORT6
    VkDeviceSize import_alignment;
    void *input[2];
#endif
    unsigned count;
#define FIELD(fn) PFN_vk##fn fn;
    COMMANDS(FIELD)
#undef FIELD
} gpu;

#if defined(LAB_GPU19) && defined(LAB_NGP)
#ifdef LAB_GEN20
static of_generation generation;
of_generation *gpu_generation(void) { return &generation; }
uint64_t gpu_session(void) { return gpu.session; }
#else
static of_interpolation interpolation;
#endif
static PFN_vkGetDeviceProcAddr graph_resolver;

static int graph_open(void *context)
{
    if (!ngp_open(context,graph_resolver)) return 1;
    ngp_close();
    return 0;
}

static int graph_record(void *context,void *cmd,const of_interpolation_input *a,
                        const of_interpolation_input *b,const void *out)
{
    (void)context;
#if defined(LAB_CAPTURE23) || defined(LAB_DISPLAY25)
    const of_vk_source *src[2]={a->resource,b->resource};
    const of_vk_target *dst=out;
    struct radv_resource buffers[3]={0};
    struct final_surface local[2];
    for (unsigned i=0;i<2;i++) {
        const of_vk_source *v=src[i];
        buffers[i]=(struct radv_resource){.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                         .buffer=v->buffer,.size=v->bytes};
        local[i]=(struct final_surface){v->device,&buffers[i],v->session,v->sequence,
                                        v->width,v->height,v->pitch,v->format,v->ready};
    }
    buffers[2]=(struct radv_resource){.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                     .buffer=dst->buffer,.size=dst->bytes};
    return !ngp_record(cmd,&local[0],&local[1],&buffers[2]);
#else
    const struct final_surface *x=a->resource,*y=b->resource;
    return x->session==a->session && y->session==b->session &&
           x->sequence==a->sequence && y->sequence==b->sequence &&
           !ngp_record(cmd,x,y,out);
#endif
}

static int graph_complete(void *context) { (void)context; return !ngp_complete(); }
static void graph_reset(void *context) { (void)context; ngp_reset(); }
static void graph_close(void *context) { (void)context; ngp_close(); }

static const of_interpolation_backend graph_backend={
    graph_open,graph_record,graph_complete,graph_reset,graph_close
};

#ifdef LAB_GEN20
uint64_t gpu_completed(void) { return generation.graph.completed; }
uint64_t gpu_seeded(void) { return generation.graph.seeded; }
#else
uint64_t gpu_completed(void) { return interpolation.completed; }
uint64_t gpu_seeded(void) { return interpolation.seeded; }
#endif
#endif

#if defined(LAB_DUAL7) && !defined(BR_PRODUCER)
const void *viewer_device_handle(void) { return gpu.c.device; }
#ifdef LAB_BENCH9
uint64_t graph_bytes(void)
{
    uint64_t bytes=gpu.c.allocated-gpu.stats.allocation_bytes;
#ifdef LAB_AGC14
    bytes+=agc_bytes();
#endif
    return bytes;
}
uint64_t probe_bytes(void) { return gpu.stats.allocation_bytes; }
#endif
#endif

#if defined(LAB_GPU7) && defined(BR_PRODUCER)
void gpu_probe_info(struct gpu_probe *info)
{
    *info=(struct gpu_probe){.clock=clock_result,.pipeline=pipeline_result,
        .heaps=gpu.c.memory.memoryHeapCount,.types=gpu.c.memory.memoryTypeCount};
    for (unsigned i=0;i<info->types;i++) {
        VkMemoryPropertyFlags flags=gpu.c.memory.memoryTypes[i].propertyFlags;
        if (flags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) info->visible++;
    }
}
#endif

#define BUFFER(i) {i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}
static const VkDescriptorSetLayoutBinding bindings[]={BUFFER(0),BUFFER(1),BUFFER(2)};
#ifdef LAB_HDR63
#include "lab_scene63.h"
enum { BYTES=3840*2160*4, SCANOUT_BYTES=30*17*65536 };
static const uint32_t hdr_sizes[]={BYTES,4};
static const struct shader hdr_scene={"scene63",lab_scene63,sizeof lab_scene63,bindings,2,
                                      {8,8,1},NULL,hdr_sizes};
void gpu_memory63(uint64_t bytes[4])
{
    bytes[1]=gpu.history[0].allocation_bytes+gpu.history[1].allocation_bytes;
    bytes[2]=gpu.stats.allocation_bytes+gpu.clock.allocation_bytes;
#ifdef LAB_HOST
    bytes[2]+=ngp_readback63();
#endif
    bytes[0]=gpu.c.allocated-bytes[1]-bytes[2];
    bytes[3]=gpu.c.peak;
}
#else
enum { BYTES=LAB_WORDS*4, SCANOUT_BYTES=BYTES };
#endif
#if defined(LAB_DISPLAY25) && defined(BR_PRODUCER)
#include "lab_resize.h"
static struct radv_resource compact_source;
static unsigned source_width=LAB_W;
static const uint32_t resize_sizes[]={1600*900*4,4,BYTES};
static const struct shader resize_pass={"resize",lab_resize,sizeof lab_resize,bindings,3,
                                        {8,8,1},NULL,resize_sizes};
#endif
#ifdef LAB_NGP
static const VkDescriptorSetLayoutBinding probe[]={BUFFER(0),BUFFER(1),BUFFER(2),BUFFER(3)};
static const uint32_t probe_sizes[]={BYTES,BYTES,SCANOUT_BYTES,12};
static const struct shader summary={"summary",lab_summary,sizeof lab_summary,probe,4,{1,1,1},NULL,probe_sizes};
const uint32_t *gpu_summary(void) { return gpu.report; }
#ifdef LAB_UHD31
#include "lab_uhd_fixture.h"
#ifdef LAB_OGM40
/* Replay only. Stand in for a renderer finishing a color attachment.
 * The transfer read completes before the adapter reuses the scratch. */
static ogm_image replay_image(VkCommandBuffer cmd,const struct final_surface *s)
{
    VkImageMemoryBarrier image={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.image=final40.image,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT};
    gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                           0,1,&ready,0,NULL,1,&image);
    VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                              .imageExtent=final40.extent};
    upload40(cmd,s->resource->buffer,image.image,image.newLayout,1,&region);
    image.oldLayout=image.newLayout;
    image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    image.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    image.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                           0,0,NULL,0,NULL,1,&image);
    return (ogm_image){s->device,image.image,final40.extent,final40.format,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT,image.newLayout,VK_SAMPLE_COUNT_1_BIT,s->session,s->sequence};
}
#endif
enum { UHD_BYTES=3840*2160*4 };
static const uint32_t expand_sizes[]={LAB_W*LAB_H*4,UHD_BYTES};
static const struct shader expand={"fixture",lab_uhd_fixture,sizeof lab_uhd_fixture,
                                   bindings,2,{16,16,1},NULL,expand_sizes};

/* Simulate a producer delivering two finished UHD surfaces. Keep the
 * original slots intact for real-frame display and signature checks. */
static int fixture_pair(VkCommandBuffer cmd,struct final_surface pair[2])
{
    for (unsigned i=0;i<2;i++) {
        struct radv_pass *p=&gpu.expand[i];
        const struct radv_resource views[]={*pair[i].resource,gpu.uhd[i]};
        if (!radv_bind(&gpu.c,p,views,2)) return 0;
        gpu.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->pipeline);
        gpu.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->layout,0,1,&p->set,0,NULL);
        gpu.CmdDispatch(cmd,240,135,1);
        pair[i].resource=&gpu.uhd[i];
        pair[i].width=3840;
        pair[i].height=2160;
        pair[i].pitch=3840*4;
    }
    radv_dependency((struct barriers){.legacy=gpu.CmdPipelineBarrier},cmd);
    return 1;
}
#endif
#endif
static const uint32_t sizes[]={BYTES,BYTES,SCANOUT_BYTES};
#if defined(LAB_X2_28) && defined(LAB_NGP)
#include "lab_occlusion.h"
#include "lab_reveal.h"
#include "lab_refine.h"
static const struct shader filters[]={
    {"occlusion",lab_occlusion,sizeof lab_occlusion,bindings,3,{8,8,1},NULL,sizes},
    {"reveal",lab_reveal,sizeof lab_reveal,bindings,3,{8,8,1},NULL,sizes},
    {"refine",lab_refine,sizeof lab_refine,bindings,3,{8,8,1},NULL,sizes}
};

int gpu_correction(unsigned mode)
{
    if (mode>3) return 0;
    gpu.mode=mode;
    return 1;
}
#endif
static const struct shader blend={"lab_blend",lab_blend,sizeof lab_blend,bindings,3,{128,1,1},NULL,sizes};

#ifndef LAB_VIEWER
static const uint32_t source_sizes[]={BYTES,4};
static const struct shader sources[SCENES]={
    {"orbit",lab_orbit,sizeof lab_orbit,bindings,2,{8,8,1},NULL,source_sizes},
    {"coast",lab_coast,sizeof lab_coast,bindings,2,{8,8,1},NULL,source_sizes}
};

#endif
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)
#define OK(call) CHECK((call)==VK_SUCCESS)

#if defined(LAB_VIEWER) && !defined(LAB_HDR63) && (!defined(LAB_RENDERER8) || defined(BR_PRODUCER))
#define LAB_BORROW_DEVICE
#endif

int gpu_open(void)
{
    struct radv_context *c=&gpu.c;
#ifdef LAB_BORROW_DEVICE
    of_fsr_radv_device borrowed;
    CHECK(viewer_open(&borrowed));
    VkDevice device=c->device=borrowed.device;
    unsigned family=borrowed.family;
    PFN_vkGetDeviceProcAddr GetDeviceProcAddr=(PFN_vkGetDeviceProcAddr)
        borrowed.resolve(borrowed.instance,"vkGetDeviceProcAddr");
    PFN_vkGetPhysicalDeviceMemoryProperties properties=(PFN_vkGetPhysicalDeviceMemoryProperties)
        borrowed.resolve(borrowed.instance,"vkGetPhysicalDeviceMemoryProperties");
    CHECK(GetDeviceProcAddr && properties);
    properties(borrowed.physical,&c->memory);
#else
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    PFN_vkCreateInstance create=(PFN_vkCreateInstance)RESOLVE(NULL,"vkCreateInstance");
    CHECK(create);
    VkInstance instance;
    OK(create(&ci,NULL,&instance));
    gpu.instance=instance;
#define LOAD(name) PFN_vk##name name=(PFN_vk##name)RESOLVE(instance,"vk" #name); CHECK(name)
    LOAD(DestroyInstance);
    gpu.DestroyInstance=DestroyInstance;
    LOAD(EnumeratePhysicalDevices);
    LOAD(GetPhysicalDeviceMemoryProperties);
    LOAD(GetPhysicalDeviceQueueFamilyProperties);
    LOAD(CreateDevice);
    LOAD(GetDeviceProcAddr);
#undef LOAD
    uint32_t count=1;
    VkPhysicalDevice physical;
    VkResult rc=EnumeratePhysicalDevices(instance,&count,&physical);
    CHECK((rc==VK_SUCCESS || rc==VK_INCOMPLETE) && count);
    GetPhysicalDeviceMemoryProperties(physical,&c->memory);
    VkQueueFamilyProperties families[32];
    count=32;
    GetPhysicalDeviceQueueFamilyProperties(physical,&count,families);
    unsigned family=0;
    while (family<count && !(families[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) ++family;
    CHECK(family<count);
    float priority=1;
    VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    const char *extension=VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME;
    VkDeviceCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,
        .pQueueCreateInfos=&qc,.enabledExtensionCount=1,.ppEnabledExtensionNames=&extension};
#ifdef LAB_HDR63
    VkPhysicalDeviceFeatures features={.shaderStorageImageExtendedFormats=VK_TRUE};
    dc.pEnabledFeatures=&features;
#endif
    VkDevice device;
    OK(CreateDevice(physical,&dc,NULL,&device));
    c->device=device;
#endif
#ifdef LAB_IMPORT6
#ifdef LAB_BORROW_DEVICE
    VkPhysicalDevice physical=borrowed.physical;
    PFN_vkGetPhysicalDeviceProperties2 get_props=(PFN_vkGetPhysicalDeviceProperties2)
        borrowed.resolve(borrowed.instance,"vkGetPhysicalDeviceProperties2");
#else
    PFN_vkGetPhysicalDeviceProperties2 get_props=(PFN_vkGetPhysicalDeviceProperties2)
        RESOLVE(instance,"vkGetPhysicalDeviceProperties2");
#endif
    if (get_props) {
        VkPhysicalDeviceExternalMemoryHostPropertiesEXT host={
            .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_MEMORY_HOST_PROPERTIES_EXT};
        VkPhysicalDeviceProperties2 props={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&host};
        get_props(physical,&props);
        gpu.import_alignment=host.minImportedHostPointerAlignment;
    }
#endif
#define GET(fn) (PFN_vk##fn)GetDeviceProcAddr(device,"vk" #fn)
#define LOAD(fn) gpu.fn=GET(fn); CHECK(gpu.fn);
    COMMANDS(LOAD)
#undef LOAD
#define LOAD(fn) c->fn=GET(fn); CHECK(c->fn);
    RADV_FUNCTIONS(LOAD)
#undef LOAD
    gpu.GetDeviceQueue(device,family,0,&gpu.queue);
    for (unsigned i=0;i<2;i++) {
        stream *st=i?&gpu.presenter:&gpu.producer;
        VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex=family,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
        VkCommandPool pool;
        OK(gpu.CreateCommandPool(device,&pc,NULL,&pool));
        st->pool=pool;
        VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool=pool,.commandBufferCount=1};
        OK(gpu.AllocateCommandBuffers(device,&ca,&st->cmd));
        VkFenceCreateInfo fc={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VkFence fence;
        OK(gpu.CreateFence(device,&fc,NULL,&fence));
        st->fence=fence;
    }
#if (!defined(LAB_GPU7) || !defined(BR_PRODUCER)) && !defined(LAB_RENDERER8)
    for (unsigned i=0;i<2;i++) {
        OK(radv_allocate(c,&gpu.history[i],VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_FORMAT_UNDEFINED,(VkExtent3D){0},BYTES));
#if defined(LAB_BRIDGE) || defined(LAB_HOST) || (defined(LAB_VIEWER) && !defined(LAB_NGP))
        void *mapped;
        OK(gpu.MapMemory(device,gpu.history[i].memory,0,VK_WHOLE_SIZE,0,&mapped));
        gpu.mapped[i]=mapped;
#endif
    }
#endif
#ifndef LAB_VIEWER
#if defined(LAB_GPU7) && defined(BR_PRODUCER)
    clock_result=radv_allocate(c,&gpu.clock,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                               VK_FORMAT_UNDEFINED,(VkExtent3D){0},4);
    pipeline_result=radv_compile(c,sources+ORBIT,gpu.scene+ORBIT);
    CHECK(pipeline_result==VK_SUCCESS);
    if (clock_result!=VK_SUCCESS) {
        CHECK(gpu.import_alignment && !((uintptr_t)clock_page%gpu.import_alignment)
              && !(sizeof clock_page%gpu.import_alignment));
        CHECK(radv_import_usage(c,&gpu.clock,clock_page,sizeof clock_page,
            gpu.GetMemoryHostPointerPropertiesEXT,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT));
    }
    (void)blend;
#else
    OK(radv_allocate(c,&gpu.clock,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                     VK_FORMAT_UNDEFINED,(VkExtent3D){0},4));
    for (unsigned i=0;i<SCENES;i++) OK(radv_compile(c,sources+i,gpu.scene+i));
#endif
#endif
#if !defined(LAB_GPU7) || !defined(BR_PRODUCER)
    OK(radv_compile(c,&blend,&gpu.pass));
#elif defined(LAB_RENDERER8)
    (void)blend;
#ifdef LAB_DISPLAY25
    OK(radv_compile(c,&resize_pass,&gpu.pass));
#endif
#endif
#ifdef LAB_NGP
    OK(radv_allocate(c,&gpu.stats,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,(VkExtent3D){0},12));
    void *report;
    OK(gpu.MapMemory(device,gpu.stats.memory,0,VK_WHOLE_SIZE,0,&report));
    gpu.report=report;
    OK(radv_compile(c,&summary,&gpu.summary));
#ifdef LAB_HDR63
    OK(radv_allocate(c,&gpu.clock,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,(VkExtent3D){0},4));
    OK(radv_compile(c,&hdr_scene,gpu.scene));
#endif
#ifdef LAB_UHD31
#ifdef LAB_OGM40
    adapter40=(ogm_adapter){device,GET(CmdCopyImageToBuffer),gpu.CmdPipelineBarrier};
    upload40=GET(CmdCopyBufferToImage);
    CHECK(upload40 && adapter40.copy);
    OK(radv_allocate(c,&final40,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,VK_FORMAT_B8G8R8A8_SRGB,
                     (VkExtent3D){3840,2160,1},0));
#endif
    for (unsigned i=0;i<2;i++) {
        OK(radv_allocate(c,gpu.uhd+i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                         (VkExtent3D){0},UHD_BYTES));
        OK(radv_compile(c,&expand,gpu.expand+i));
    }
#endif
#ifdef LAB_X2_28
    for (unsigned i=0;i<3;i++) OK(radv_compile(c,filters+i,gpu.correction+i));
#endif
#ifdef LAB_GPU19
    graph_resolver=GetDeviceProcAddr;
#ifdef LAB_GEN20
    return of_generation_open(&generation,&graph_backend,c)?0:__LINE__;
#else
    return of_interpolation_open(&interpolation,&graph_backend,c)?0:__LINE__;
#endif
#else
    return ngp_open(c,GetDeviceProcAddr);
#endif
#else
    return 0;
#endif
}

#if defined(LAB_BRIDGE) && (defined(LAB_HOST) || defined(LAB_IMPORT6))
int gpu_import_history(void *pages,unsigned stride)
{
    CHECK(pages && stride>=BYTES && !gpu.count);
    /* Keep both local buffers usable if either import fails. */
    struct radv_resource slots[2]={0};
    void *maps[2]={0};
    VkBufferUsageFlags usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
#if defined(LAB_RENDERER8) && defined(BR_PRODUCER)
    usage|=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
#endif
#ifdef LAB_IMPORT6
    CHECK(!gpu.input[0] && gpu.import_alignment && !((uintptr_t)pages%gpu.import_alignment)
          && !(stride%gpu.import_alignment));
#else
    usage|=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
#endif
    for (unsigned i=0;i<2;i++) {
        if (!radv_import_usage(&gpu.c,&slots[i],(char *)pages+i*stride,stride,
            gpu.GetMemoryHostPointerPropertiesEXT,usage,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) goto failed;
        if (gpu.MapMemory(gpu.c.device,slots[i].memory,0,VK_WHOLE_SIZE,0,&maps[i])) goto failed;
    }
    for (unsigned i=0;i<2;i++) {
        struct radv_resource *r=&gpu.history[i];
        if (gpu.mapped[i]) gpu.UnmapMemory(gpu.c.device,r->memory);
        radv_release(&gpu.c,r);
        *r=slots[i];
        gpu.mapped[i]=maps[i];
#ifdef LAB_IMPORT6
        gpu.input[i]=(char *)pages+i*stride;
#endif
    }
    return 0;
failed:
    for (unsigned i=0;i<2;i++) {
        if (maps[i]) gpu.UnmapMemory(gpu.c.device,slots[i].memory);
        radv_release(&gpu.c,&slots[i]);
    }
    return __LINE__;
}
#endif

int gpu_attach(void *base,unsigned stride,unsigned count)
{
    CHECK(base && stride>=SCANOUT_BYTES && count>=2 && count<=4 && !gpu.count);
    for (unsigned i=0;i<count;i++)
        CHECK(radv_import_slot(&gpu.c,gpu.outputs+i,(char *)base+i*stride,stride,
                               gpu.GetMemoryHostPointerPropertiesEXT));
    gpu.count=count;
    return 0;
}

#if defined(LAB_HOST) || (defined(LAB_GPU7) && defined(BR_PRODUCER)) || (defined(LAB_VIEWER) && !defined(LAB_NGP))
uint32_t *gpu_history(unsigned index)
{
    VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=gpu.history[index%2].memory,.size=VK_WHOLE_SIZE};
    if (gpu.InvalidateMappedMemoryRanges(gpu.c.device,1,&range)) return NULL;
    return gpu.mapped[index%2];
}
#endif

static int submit_and_wait(VkCommandBuffer cmd,stream *st)
{
    VkDevice device=gpu.c.device;
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    OK(gpu.ResetFences(device,1,&st->fence));
    CHECK(!pthread_mutex_lock(&queue_lock));
    VkResult rc=gpu.QueueSubmit(gpu.queue,1,&submit,st->fence);
    pthread_mutex_unlock(&queue_lock);
    OK(rc);
    uint64_t timeout=2000000000ull;
#if defined(LAB_HOST) && defined(LAB_VIEWER)
    /* Full scenes on a software Vulkan ICD can exceed the console timeout. */
    timeout=120000000000ull;
#endif
    if (gpu.WaitForFences(device,1,&st->fence,VK_TRUE,timeout)!=VK_SUCCESS) return -__LINE__;
    return 0;
}

static int dispatch(stream *st,struct radv_pass *pass,const struct radv_resource *resources,
                    unsigned id)
{
    int source=st==&gpu.producer;
    VkCommandBuffer cmd=st->cmd;
    OK(gpu.ResetCommandBuffer(cmd,0));
    int direct=0;
#ifdef LAB_NGP
    direct=!source && id;
#endif
#if defined(LAB_DISPLAY25) && defined(BR_PRODUCER)
    CHECK(radv_bind(&gpu.c,pass,resources,3));
#else
    if (!direct) CHECK(radv_bind(&gpu.c,pass,resources,source?2:3));
#endif
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    OK(gpu.BeginCommandBuffer(cmd,&begin));
#ifdef LAB_NGP
    if (direct) {
        const struct final_surface *a=&gpu.final[(id-1)%2],*b=&gpu.final[id%2];
        CHECK(a->sequence==id-1 && b->sequence==id);
#ifdef LAB_AGC14
        CHECK(agc_prepare(cmd,a,b));
        VkMemoryBarrier exported={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT};
        gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,1,&exported,0,NULL,0,NULL);
        OK(gpu.EndCommandBuffer(cmd));
#ifdef LAB_AGC_V2
        agc_mark(VK_PREP);
#endif
        int prior=submit_and_wait(cmd,st);
        if (prior) return prior;
#ifdef LAB_AGC_V2
        agc_mark(VK_IN);
#endif
        int generated=agc_generate(a,b);
        if (generated) return generated;
        OK(gpu.ResetCommandBuffer(cmd,0));
        OK(gpu.BeginCommandBuffer(cmd,&begin));
        VkMemoryBarrier imported={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
        gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&imported,0,NULL,0,NULL);
#endif
#ifdef LAB_UHD31
        struct final_surface pair[]={*a,*b};
        CHECK(fixture_pair(cmd,pair));
        a=pair;
        b=pair+1;
#endif
#if defined(LAB_CAPTURE23) || defined(LAB_DISPLAY25)
        const of_vk_generation adapter={gpu.c.device,LAB_W,LAB_H,BYTES};
        const of_vk_target target={gpu.c.device,resources[2].buffer,resources[2].size};
        of_vk_source input[2];
        for (unsigned j=0;j<2;j++) {
            const struct final_surface *v=j?b:a;
            input[j]=(of_vk_source){v->device,v->resource->buffer,v->resource->size,v->format,
                                    v->width,v->height,v->pitch,v->session,v->sequence,v->ready};
        }
        CHECK(of_vk_generation_record(&generation,&adapter,cmd,input,input+1,&target));
#elif defined(LAB_LIVE41)
        CHECK(ogm_imported(&generation,gpu.c.device,cmd,a,b,&resources[2]));
#elif defined(LAB_OGM40)
        ogm_image final=replay_image(cmd,b);
        CHECK(ogm_record(&generation,&adapter40,cmd,a,b,&final,&resources[2]));
#elif defined(LAB_GEN20)
        CHECK(of_generation_record(&generation,cmd,a,b,&resources[2]));
#elif defined(LAB_GPU19)
        const of_interpolation_input x={a,a->session,a->sequence},y={b,b->session,b->sequence};
        CHECK(of_interpolation_record(&interpolation,cmd,&x,&y,&resources[2]));
#else
        int rc=ngp_record(cmd,a,b,&resources[2]);
        if (rc) return rc;
#endif
    }
#endif
    if (source) {
        gpu.CmdUpdateBuffer(cmd,gpu.clock.buffer,0,4,&id);
        VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
        gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                               0,1,&ready,0,NULL,0,NULL);
    }
    if (!direct) {
        gpu.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->pipeline);
        gpu.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->layout,0,1,&pass->set,0,NULL);
#ifdef LAB_HDR63
        if (source) gpu.CmdDispatch(cmd,480,270,1);
        else gpu.CmdDispatch(cmd,3840*2160/128,1,1);
#else
        if (source) gpu.CmdDispatch(cmd,LAB_W/8,9*128/8,1);
        else gpu.CmdDispatch(cmd,LAB_WORDS/128,1,1);
#endif
    }
#ifdef LAB_NGP
    if (!source) {
        VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
#ifdef LAB_X2_28
        if (direct && gpu.mode) ready.dstAccessMask|=VK_ACCESS_SHADER_WRITE_BIT;
#endif
        gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                               0,1,&ready,0,NULL,0,NULL);
#ifdef LAB_X2_28
        if (direct && gpu.mode) {
            struct radv_pass *filter=gpu.correction+gpu.mode-1;
            CHECK(radv_bind(&gpu.c,filter,resources,3));
            gpu.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,filter->pipeline);
            gpu.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,filter->layout,0,1,&filter->set,0,NULL);
            gpu.CmdDispatch(cmd,LAB_W/8,LAB_H/8,1);
            gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                   0,1,&ready,0,NULL,0,NULL);
        }
#endif
        const struct radv_resource checks[]={resources[0],resources[1],resources[2],gpu.stats};
        CHECK(radv_bind(&gpu.c,&gpu.summary,checks,4));
        gpu.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,gpu.summary.pipeline);
        gpu.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,gpu.summary.layout,0,1,&gpu.summary.set,0,NULL);
        gpu.CmdDispatch(cmd,1,1,1);
    }
#endif
    VkMemoryBarrier visible={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask=VK_ACCESS_HOST_READ_BIT|(source?VK_ACCESS_SHADER_READ_BIT:0)};
    gpu.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_HOST_BIT|(source?VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT:0),
        0,1,&visible,0,NULL,0,NULL);
    OK(gpu.EndCommandBuffer(cmd));
#if defined(LAB_AGC_V2) && defined(LAB_NGP)
    if (direct) agc_mark(VK_FINISH);
#endif
    int rc=submit_and_wait(cmd,st);
#ifdef LAB_NGP
    if (!rc && !source) {
        VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
            .memory=gpu.stats.memory,.size=VK_WHOLE_SIZE};
        OK(gpu.InvalidateMappedMemoryRanges(gpu.c.device,1,&range));
    }
#endif
    return rc;
}

int gpu_source(unsigned scene,unsigned id)
{
    CHECK(scene<SCENES && id<=LAB_PAIRS);
#if defined(LAB_GPU7) && defined(BR_PRODUCER)
    CHECK(scene==ORBIT && gpu.input[id%2]);
#endif
#ifdef LAB_VIEWER
#ifdef LAB_NGP
    struct final_surface *s=&gpu.final[id%2];
    s->ready=0;
    if (!id) ++gpu.session;
#ifdef LAB_HDR63
    const struct radv_resource views[]={gpu.history[id%2],gpu.clock};
    int result=dispatch(&gpu.producer,gpu.scene,views,id);
    if (!result) *s=(struct final_surface){gpu.c.device,&gpu.history[id%2],gpu.session,id,
        3840,2160,3840*4,VK_FORMAT_A2R10G10B10_UNORM_PACK32,1};
    return result;
#else
#endif
#if defined(LAB_BRIDGE) && !defined(BR_PRODUCER)
    if (bridge_mode()) {
#ifdef LAB_IMPORT6
        void *input=gpu.input[id%2];
#ifdef LAB_DUAL7
        int ready=bridge_receive(id,input);
        if (ready<0) return ready;
        CHECK(ready);
#else
        CHECK(bridge_receive(id,input?input:gpu.mapped[id%2]));
#endif
#else
        CHECK(bridge_receive(id,bridge_mode()==IMPORTED?
            (char *)bridge_pages()+(id%2)*BR_STRIDE:gpu.mapped[id%2]));
#endif
        VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
            .memory=gpu.history[id%2].memory,.size=VK_WHOLE_SIZE};
        OK(gpu.FlushMappedMemoryRanges(gpu.c.device,1,&range));
        *s=(struct final_surface){gpu.c.device,&gpu.history[id%2],
            gpu.session,id,LAB_W,LAB_H,LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
        return 0;
    }
#endif
#if defined(LAB_DISPLAY25) && defined(BR_PRODUCER)
    if (source_width!=LAB_W) {
        VkCommandBuffer draw=viewer_frame(scene,id,compact_source.buffer,compact_source.size);
        CHECK(draw);
        int status=submit_and_wait(draw,&gpu.producer);
        if (status) return status;
        const struct radv_resource slots[]={compact_source,gpu.clock,gpu.history[id%2]};
        return dispatch(&gpu.producer,&gpu.pass,slots,source_width);
    }
#endif
#ifdef LAB_LIVE41
#ifdef BR_PRODUCER
    static uint64_t producer_session;
    if (!id) ++producer_session;
    const struct final_surface slot={gpu.c.device,&gpu.history[id%2],producer_session,id,
        LAB_W,LAB_H,LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
    VkCommandBuffer cmd=viewer_frame(scene,id,&slot);
#else
    /* A missing producer must not fall back to a local renderer. */
    return __LINE__;
#endif
#else
    VkCommandBuffer cmd=viewer_frame(scene,id,gpu.history[id%2].buffer,BYTES);
#endif
#if !defined(LAB_LIVE41) || defined(BR_PRODUCER)
    CHECK(cmd);
    int rc=submit_and_wait(cmd,&gpu.producer);
#ifdef LAB_NGP
    if (!rc) *s=(struct final_surface){gpu.c.device,&gpu.history[id%2],
        gpu.session,id,LAB_W,LAB_H,LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
#endif
    return rc;
#endif
#endif
#else
    const struct radv_resource resources[]={gpu.history[id%2],gpu.clock};
    return dispatch(&gpu.producer,gpu.scene+scene,resources,id);
#endif
}

int gpu_render(const lab_frame *f)
{
#ifdef LAB_NGP
    if (f->slot>=gpu.count || (f->kind==MID && (!f->b || f->a!=f->b-1))) {
#ifdef LAB_GEN20
        /* Reject malformed frame metadata before touching stream state. */
#elif defined(LAB_GPU19)
        of_interpolation_reset(&interpolation);
#else
        ngp_reset();
#endif
        return __LINE__;
    }
#else
    CHECK(f->slot<gpu.count);
#endif
    unsigned a=f->a%2,b=f->kind==MID?f->b%2:a;
    const struct radv_resource resources[]={gpu.history[a],gpu.history[b],gpu.outputs[f->slot]};
#ifdef LAB_NGP
    if (f->kind==MID) {
#ifdef LAB_AGC_V2
        agc_time=(struct agc_sample){.start=sceKernelGetProcessTime()};
#endif
        int rc=dispatch(&gpu.presenter,&gpu.pass,resources,f->b);
#ifdef LAB_AGC_V2
        agc_mark(VK_OUT);
#endif
#ifdef LAB_GEN20
        if (!of_generation_finish(&generation,!rc) && !rc) rc=__LINE__;
#elif defined(LAB_GPU19)
        if (!of_interpolation_finish(&interpolation,!rc) && !rc) rc=__LINE__;
#else
        if (!rc) rc=ngp_complete();
        if (rc) ngp_reset();
#endif
        return rc;
    }
#ifdef LAB_GEN20
    CHECK(f->kind==REAL);
#elif defined(LAB_GPU19)
    if (f->kind==HOLD || !f->b) CHECK(of_interpolation_reset(&interpolation));
#else
    if (f->kind==HOLD || !f->b) ngp_reset();
#endif
#endif
    return dispatch(&gpu.presenter,&gpu.pass,resources,0);
}

void gpu_detach(void)
{
    for (unsigned i=0;i<4;i++) radv_release(&gpu.c,gpu.outputs+i);
    gpu.count=0;
}

void gpu_close(void)
{
    VkDevice device=gpu.c.device;
    if (device && gpu.DestroyDevice) {
#ifdef LAB_NGP
#ifdef LAB_GEN20
        of_generation_close(&generation);
#elif defined(LAB_GPU19)
        of_interpolation_close(&interpolation);
#else
        ngp_close();
#endif
        if (gpu.report) gpu.UnmapMemory(device,gpu.stats.memory);
#ifdef LAB_X2_28
        for (unsigned i=0;i<3;i++) radv_retire(&gpu.c,gpu.correction+i);
#endif
        radv_retire(&gpu.c,&gpu.summary);
#ifdef LAB_OGM40
        radv_release(&gpu.c,&final40);
#endif
#ifdef LAB_UHD31
        for (unsigned i=0;i<2;i++) {
            radv_retire(&gpu.c,gpu.expand+i);
            radv_release(&gpu.c,gpu.uhd+i);
        }
#endif
        radv_release(&gpu.c,&gpu.stats);
#endif
        radv_retire(&gpu.c,&gpu.pass);
        for (unsigned i=0;i<SCENES;i++) radv_retire(&gpu.c,gpu.scene+i);
        radv_release(&gpu.c,&gpu.clock);
#if defined(LAB_DISPLAY25) && defined(BR_PRODUCER)
        radv_release(&gpu.c,&compact_source);
#endif
        for (unsigned i=0;i<2;i++) {
            if (gpu.mapped[i]) gpu.UnmapMemory(device,gpu.history[i].memory);
            radv_release(&gpu.c,gpu.history+i);
        }
        for (unsigned i=0;i<2;i++) {
            stream *st=i?&gpu.presenter:&gpu.producer;
            if (st->fence) gpu.DestroyFence(device,st->fence,NULL);
            if (st->pool) gpu.DestroyCommandPool(device,st->pool,NULL);
        }
#ifndef LAB_BORROW_DEVICE
        gpu.DestroyDevice(device,NULL);
#endif
    }
#ifdef LAB_BORROW_DEVICE
    viewer_close();
#else
    if (gpu.instance && gpu.DestroyInstance) gpu.DestroyInstance(gpu.instance,NULL);
#endif
}
