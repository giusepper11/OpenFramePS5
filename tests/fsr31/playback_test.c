/* Independent Vulkan host smoke test for the fixed public FP32 profile. */
#define OF_ENABLE_RADV
#include <openframe/fsr31.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)

static float scene[128*128*4], depth[64*64], motion[64*64*2];
static float real[128*128*4], generated[128*128*4];

int main(void)
{
    VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo info = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VkInstance instance;
    CHECK(!vkCreateInstance(&info,NULL,&instance));
    VkPhysicalDevice gpu;
    uint32_t n=1;
    VkResult found=vkEnumeratePhysicalDevices(instance,&n,&gpu);
    CHECK(n && (found==VK_SUCCESS || found==VK_INCOMPLETE));
    VkQueueFamilyProperties props[32];
    n=32;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,props);
    uint32_t family=0;
    while (family<n && !(props[family].queueFlags & VK_QUEUE_COMPUTE_BIT)) ++family;
    CHECK(family<n);
    float priority=1;
    VkDeviceQueueCreateInfo queue={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures features={.shaderStorageImageExtendedFormats=VK_TRUE};
    VkDeviceCreateInfo create={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount=1,.pQueueCreateInfos=&queue,.pEnabledFeatures=&features};
    VkDevice device;
    CHECK(!vkCreateDevice(gpu,&create,NULL,&device));
    of_fsr_radv_device desc={OF_FSR_VERSION,sizeof desc,instance,gpu,device,vkGetInstanceProcAddr,family,0};
    of_fsr_radv_session *session=NULL;
    CHECK(of_fsr_radv_open(&desc,&session)==OF_FSR_OK);
    for (unsigned i=0;i<128*128*4;++i) scene[i]=i%4==3?1.f:.5f;
    for (unsigned i=0;i<64*64;++i) depth[i]=.5f;
    for (int mode=OF_UPSCALE;mode<=OF_COMBINED;++mode) {
        of_fsr_context *ctx=NULL;
        uint64_t ready=0, ns, bytes;
        CHECK(of_fsr_radv_create(session,1,&ready,(of_fsr_mode)mode,&ctx)==OF_FSR_OK);
        CHECK(of_fsr_radv_close(&session)==OF_PENDING);
        unsigned side=mode==OF_NATIVE_AA?64:128;
        of_fsr_frame f={.version=OF_FSR_VERSION,.size=sizeof f,.view=1,.mode=(of_fsr_mode)mode,
            .id=1,.time_us=16000,.delta_us=16000,.render={64,64},.display={side,side},
            .depth_range=OF_FORWARD,.direction=OF_TO_PREVIOUS,.motion_scale={1,1},.ui=OF_NO_UI,
            .near_z=1,.far_z=100,.vertical_fov=1.57079633f,.meters_per_unit=1,.pre_exposure=1,
            .ready_fence=&ready,.ready_value=1};
        f.color=(of_fsr_image){scene,1,mode==OF_FG?f.display:f.render,OF_RGBA32F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
        f.depth=(of_fsr_image){depth,1,f.render,OF_R32F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
        f.motion=(of_fsr_image){motion,1,f.render,OF_RG32F,OF_LINEAR,OF_SAMPLE,OF_READABLE};
        f.real_output=(of_fsr_image){real,1,f.display,OF_RGBA32F,OF_LINEAR,OF_STORAGE,OF_WRITABLE};
        f.generated_output=f.real_output;
        f.generated_output.handle=generated;
        f.jitter[0]=.25f;
        CHECK(of_fsr_submit(ctx,&f)==OF_UNSUPPORTED_MODE);
        f.jitter[0]=0;
        CHECK(of_fsr_submit(ctx,&f)==OF_PENDING);
        generated[0]=-1;
        for (ready=1;ready<=2;++ready) {
            f.id=f.ready_value=ready;
            f.time_us=16000*ready;
            real[0]=-1;
            CHECK(of_fsr_submit(ctx,&f)==OF_FSR_OK);
            CHECK(of_fsr_destroy(&ctx)==OF_PENDING);
            of_fsr_status result;
            do { result=of_fsr_poll(ctx); } while (result==OF_PENDING);
            CHECK(result==OF_FSR_OK);
            CHECK(mode==OF_FG || (real[0]>.4f && real[0]<.6f));
            if (mode>=OF_FG) CHECK(ready==1 ? generated[0]==-1 : generated[0]>=0);
        }
        CHECK(of_fsr_radv_metrics(session,&ns,&bytes)==OF_FSR_OK && bytes);
        CHECK(of_fsr_destroy(&ctx)==OF_FSR_OK);
    }
    CHECK(of_fsr_radv_close(&session)==OF_FSR_OK && !session);
    vkDestroyDevice(device,NULL);
    vkDestroyInstance(instance,NULL);
    return 0;
}
