/* Host only. Real Vulkan submissions, simulated title and display events. */
#ifndef LAB_HOST
#error Host fixture only
#endif
#include "stream.h"
#include "../ogm/motion.h"
#include "../../display_pattern.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int test_app=1;
int sceSystemServiceGetAppIdOfRunningBigApp(void) { return test_app; }
int sceSystemServiceGetAppTitleId(int app,char *id)
{
    assert(app==test_app);
    strcpy(id,getenv("TEST_MISMATCH")?"PPSA00000":"PPSA01547");
    return 0;
}

#define VK(call) assert((call)==VK_SUCCESS)
enum { BYTES=LAB_W*LAB_H*4 };
static struct radv_context ctx;
static VkInstance instance;
static VkQueue queue;
static VkCommandPool pool;
static VkCommandBuffer cmd;
static VkFence fence;
static struct radv_resource buffers[4];
static uint32_t *data[4];
static struct final_surface layer;
static FILE *clip;
static unsigned index34,flips;
static unsigned seeded,retired;

#ifdef LAB_RAGE42
const uint32_t *test_pixels(unsigned i) { return data[i]; }
unsigned test_pairs=2;
#endif

static VkMappedMemoryRange range(unsigned i)
{
    return (VkMappedMemoryRange){.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=buffers[i].memory,.size=VK_WHOLE_SIZE};
}

static void read_frame(unsigned i)
{
#ifdef LAB_SHARED43
    extern void test43_read(int,VkDevice,const struct radv_resource *,void *,FILE *);
    test43_read(test_app,ctx.device,buffers+i,data[i],clip);
#else
    assert(fread(data[i],1,BYTES,clip)==BYTES);
#endif
    VkMappedMemoryRange r=range(i);
    VK(vkFlushMappedMemoryRanges(ctx.device,1,&r));
}

static int acquire(void *user,x2_pair *p)
{
    (void)user;
#ifdef LAB_RAGE42
    if (index34==test_pairs) return 0;
#else
    if (index34==2) return 0;
#endif
    unsigned a=index34%2,b=1-a;
    if (!index34 && !seeded) read_frame(a);
    read_frame(b);
    VK(vkResetCommandPool(ctx.device,pool,0));
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK(vkBeginCommandBuffer(cmd,&begin));
    p->a=(struct final_surface){ctx.device,buffers+a,1,index34,LAB_W,LAB_H,
                                LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
    p->b=p->a;
    p->b.resource=buffers+b;
    p->b.sequence=++index34;
    p->device=ctx.device;
    p->cmd=cmd;
    p->mid=buffers+2;
    if (index34==2) {
        /* Synthetic opaque text strokes, partially transparent surrounds
         * and an unmasked moving map area. No game-provided mask. */
        memset(data[3],0,BYTES);
        ogm_motion motion[LAB_W]={0};
        for (unsigned x=32;x<240;x++) {
            if (x%4==1) motion[x].x=-1;
            if (x%4==2) motion[x].y=16;
        }
        for (unsigned y=32;y<88;y++) {
            uint32_t *row=data[3]+y*LAB_W;
            for (unsigned x=32;x<240;x++)
                row[x]=x%4==3?0x80abcdefu:0xff123456u;
            ogm_mask(row,motion,LAB_W);
        }
        VkMappedMemoryRange r=range(3);
        VK(vkFlushMappedMemoryRanges(ctx.device,1,&r));
        layer=p->b;
        layer.resource=buffers+3;
        p->fixed_hud=&layer;
    }
    return 1;
}

int test_next(void *user,x2_frame *frame)
{
    if (!seeded) {
        read_frame(0);
        frame->color=(struct final_surface){ctx.device,buffers,1,0,LAB_W,LAB_H,
                                            LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
        seeded=1;
        return 1;
    }
    assert(retired==index34);
    x2_pair pair={0};
    int rc=acquire(user,&pair);
    if (rc==1) *frame=(x2_frame){pair.b,pair.cmd,pair.mid,pair.fixed_hud};
    return rc;
}

void test_retire(void *user,uint64_t session,uint64_t sequence)
{
    (void)user;
    assert(session==1 && sequence==retired && flips==2*(retired+1));
    retired++;
}

static int submit(void *user,const x2_pair *p)
{
    (void)user;
    VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(p->cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_HOST_BIT,0,1,&ready,0,NULL,0,NULL);
    VK(vkEndCommandBuffer(p->cmd));
    VkSubmitInfo info={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount=1,.pCommandBuffers=&p->cmd};
    VK(vkResetFences(ctx.device,1,&fence));
    VK(vkQueueSubmit(queue,1,&info,fence));
    VK(vkWaitForFences(ctx.device,1,&fence,VK_TRUE,120000000000ull));
    return 1;
}

static uint64_t display(void *user,const x2_pair *p,int kind)
{
    (void)user;
    assert(kind==(flips%2?REAL:MID) && p->b.sequence==flips/2+1);
    if (kind==MID) {
        VkMappedMemoryRange r=range(2);
        VK(vkInvalidateMappedMemoryRanges(ctx.device,1,&r));
        const uint32_t *linear=ngp_pixels();
        assert(linear && memcmp(linear,data[0],BYTES) && memcmp(linear,data[1],BYTES));
        unsigned different=0,protected=0;
        for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
            unsigned i=y*LAB_W+x,a=data[0][i],b=data[1][i];
            int fixed=index34==2 && y>=32 && y<88 && x>=32 && x<240 && x%4==0;
            assert((fixed?0xff123456u:linear[i])==data[2][display_tile(x,y,LAB_COLS)]);
            protected+=fixed;
            different+=linear[i]!=((a&b)+(((a^b)&0xfefefefeu)>>1));
        }
        assert(different);
        printf("host simulated display pair=%u protected=%u pixels_different_from_average=%u\n",
               index34,protected,different);
    }
    return ++flips;
}

static int drain(void *user)
{
    (void)user;
    VK(vkDeviceWaitIdle(ctx.device));
    return 1;
}

static void release(void *user)
{
    (void)user;
    for (unsigned i=0;i<4;i++) {
        vkUnmapMemory(ctx.device,buffers[i].memory);
        radv_release(&ctx,buffers+i);
    }
    vkDestroyFence(ctx.device,fence,NULL);
    vkDestroyCommandPool(ctx.device,pool,NULL);
    vkDestroyDevice(ctx.device,NULL);
    vkDestroyInstance(instance,NULL);
    fclose(clip);
    assert(!ctx.live && !ctx.allocated && flips==4 && (!seeded || retired==2));
}

int lab34_connect(int app,x2_provider *p)
{
    assert(app==test_app);
    if (!getenv("TEST_CLIP")) return 0;
    clip=fopen(getenv("TEST_CLIP"),"rb");
    assert(clip);
    VkApplicationInfo application={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo init={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo=&application};
    VK(vkCreateInstance(&init,NULL,&instance));
    uint32_t n=1;
    VkPhysicalDevice physical;
    VkResult rc=vkEnumeratePhysicalDevices(instance,&n,&physical);
    assert((rc==VK_SUCCESS || rc==VK_INCOMPLETE) && n);
    VkQueueFamilyProperties families[32];
    n=32;
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&n,families);
    unsigned family=0;
    while (family<n && !(families[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) family++;
    assert(family<n);
    float priority=1;
    VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkDeviceCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount=1,.pQueueCreateInfos=&qc};
    VK(vkCreateDevice(physical,&dc,NULL,&ctx.device));
    vkGetPhysicalDeviceMemoryProperties(physical,&ctx.memory);
    vkGetDeviceQueue(ctx.device,family,0,&queue);
#define LOAD(name) ctx.name=vk##name;
    RADV_FUNCTIONS(LOAD)
#undef LOAD
    VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex=family};
    VK(vkCreateCommandPool(ctx.device,&pc,NULL,&pool));
    VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=pool,.commandBufferCount=1};
    VK(vkAllocateCommandBuffers(ctx.device,&alloc,&cmd));
    VkFenceCreateInfo fc={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VK(vkCreateFence(ctx.device,&fc,NULL,&fence));
    for (unsigned i=0;i<4;i++) {
        VK(radv_allocate(&ctx,buffers+i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         VK_FORMAT_UNDEFINED,(VkExtent3D){0},i==2?LAB_WORDS*4:BYTES));
        void *mapped;
        VK(vkMapMemory(ctx.device,buffers[i].memory,0,VK_WHOLE_SIZE,0,&mapped));
        data[i]=mapped;
    }
    *p=(x2_provider){NULL,&ctx,vkGetDeviceProcAddr,acquire,submit,display,drain,release};
    return 1;
}
