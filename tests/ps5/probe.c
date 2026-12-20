#define VK_NO_PROTOTYPES
#include "probe.h"
#include "readback.h"

#include "inventory.h"
#ifdef OPENFRAME_VIDEO
#include <openframe/fsr31.h>
int video_game(const of_fsr_radv_device *);
#endif

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define LOAD(name) PFN_vk##name name = (PFN_vk##name)resolve(instance, "vk" #name); \
    if (!name) { report->stage = "missing vk" #name; return 0; }
#define DEVICE(name) c.name = (PFN_vk##name)GetDeviceProcAddr(device, "vk" #name); \
    if (!c.name) { report->stage = "missing vk" #name; DestroyDevice(device, NULL); return 0; }

static VKAPI_ATTR VkResult VKAPI_CALL fail_memory(VkDevice device, const VkMemoryAllocateInfo *info,
                                                 const VkAllocationCallbacks *a, VkDeviceMemory *out)
{
    (void)device; (void)info; (void)a; (void)out;
    return VK_ERROR_OUT_OF_DEVICE_MEMORY;
}

static VKAPI_ATTR VkResult VKAPI_CALL fail_compile(VkDevice device, VkPipelineCache cache, uint32_t count,
    const VkComputePipelineCreateInfo *info, const VkAllocationCallbacks *a, VkPipeline *out)
{
    (void)device; (void)cache; (void)count; (void)info; (void)a;
    *out = VK_NULL_HANDLE;
    return VK_ERROR_INITIALIZATION_FAILED;
}

/* Substitute one call at a time. All preceding creates and all destroys
 * still reach the driver, including on the physical console. */
static int check_rollback(struct radv_context *c, probe_report *report)
{
    struct radv_pass p = {0};
    struct radv_resource r = {0};
    PFN_vkCreateComputePipelines compile = c->CreateComputePipelines;
    PFN_vkAllocateMemory allocate = c->AllocateMemory;
    report->stage = "pipeline rollback";
    c->CreateComputePipelines = fail_compile;
    VkResult status = radv_compile(c, &inventory[LUMA_INDEX], &p);
    c->CreateComputePipelines = compile;
    if (status != VK_ERROR_INITIALIZATION_FAILED || c->live || p.pipeline) return 0;
    ++report->cleanup_checks;
    report->stage = "image allocation rollback";
    c->AllocateMemory = fail_memory;
    status = radv_allocate(c, &r, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_FORMAT_R32_UINT,
                           (VkExtent3D){PROBE_SIDE,PROBE_SIDE,1}, 0);
    c->AllocateMemory = allocate;
    if (status != VK_ERROR_OUT_OF_DEVICE_MEMORY || c->live || r.image) return 0;
    ++report->cleanup_checks;
    return 1;
}

static int supports(const VkPhysicalDeviceLimits *l, const struct shader *s)
{
    uint32_t sampled = 0, storage = 0, uniform = 0, buffers = 0, samplers = 0;
    uint32_t total = 1;
    for (unsigned i = 0; i < 3; ++i) {
        if (s->local[i] > l->maxComputeWorkGroupSize[i]) return 0;
        total *= s->local[i];
    }
    for (unsigned i = 0; i < s->count; ++i) {
        switch (s->bindings[i].descriptorType) {
        case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE: ++sampled; break;
        case VK_DESCRIPTOR_TYPE_STORAGE_IMAGE: ++storage; break;
        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER: ++uniform; break;
        case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER: ++buffers; break;
        case VK_DESCRIPTOR_TYPE_SAMPLER: ++samplers; break;
        default: return 0;
        }
    }
    return total <= l->maxComputeWorkGroupInvocations &&
        s->count <= l->maxPerStageResources &&
        sampled <= l->maxPerStageDescriptorSampledImages && sampled <= l->maxDescriptorSetSampledImages &&
        storage <= l->maxPerStageDescriptorStorageImages && storage <= l->maxDescriptorSetStorageImages &&
        uniform <= l->maxPerStageDescriptorUniformBuffers && uniform <= l->maxDescriptorSetUniformBuffers &&
        buffers <= l->maxPerStageDescriptorStorageBuffers && buffers <= l->maxDescriptorSetStorageBuffers &&
        samplers <= l->maxPerStageDescriptorSamplers && samplers <= l->maxDescriptorSetSamplers;
}

static int synchronization_extension(PFN_vkEnumerateDeviceExtensionProperties enumerate,
                                     VkPhysicalDevice physical)
{
    VkExtensionProperties extensions[512];
    uint32_t count = COUNT(extensions);
    if (enumerate(physical, NULL, &count, extensions) != VK_SUCCESS) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const char *a = extensions[i].extensionName, *b = VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return 1;
    }
    return 0;
}

int probe_radv(PFN_vkGetInstanceProcAddr resolve, VkInstance instance,
               uint32_t application_api, VkPhysicalDevice physical, probe_report *report)
{
    if (!report) return 0;
    *report = (probe_report){.stage = "invalid instance or physical device"};
    if (!resolve || !instance || !physical) return 0;
    LOAD(GetPhysicalDeviceProperties2)
    LOAD(GetPhysicalDeviceFeatures2)
    LOAD(GetPhysicalDeviceMemoryProperties)
    LOAD(EnumerateDeviceExtensionProperties)
    LOAD(GetPhysicalDeviceFormatProperties)
    LOAD(GetPhysicalDeviceQueueFamilyProperties)
    LOAD(CreateDevice)
    LOAD(GetDeviceProcAddr)

    VkPhysicalDeviceSubgroupProperties subgroup = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES
    };
    VkPhysicalDeviceProperties2 props = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &subgroup
    };
    GetPhysicalDeviceProperties2(physical, &props);
    report->device = props.properties;
    report->stage = "Vulkan 1.2";
    report->application_api = application_api;
    if (props.properties.apiVersion < VK_API_VERSION_1_2 || application_api < VK_API_VERSION_1_2) return 0;
    report->stage = "compute subgroups";
    report->subgroup_size = subgroup.subgroupSize;
    report->missing_subgroups = (VK_SUBGROUP_FEATURE_BASIC_BIT | VK_SUBGROUP_FEATURE_ARITHMETIC_BIT |
                                 VK_SUBGROUP_FEATURE_QUAD_BIT) & ~subgroup.supportedOperations;
    if (!(subgroup.supportedStages & VK_SHADER_STAGE_COMPUTE_BIT) || report->missing_subgroups) return 0;

    const int core = application_api >= VK_API_VERSION_1_3 && props.properties.apiVersion >= VK_API_VERSION_1_3;
    const int khr = core ? 0 : synchronization_extension(EnumerateDeviceExtensionProperties, physical);
    if (khr < 0) { report->stage = "enumerate synchronization extensions"; return 0; }
    VkPhysicalDeviceSynchronization2Features sync = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES
    };
    VkPhysicalDeviceFeatures2 available = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = core || khr ? &sync : NULL };
    GetPhysicalDeviceFeatures2(physical, &available);
    if (sync.synchronization2) report->sync = core ? PROBE_CORE : PROBE_KHR;
    report->stage = "extended storage image formats";
    if (!available.features.shaderStorageImageExtendedFormats) return 0;
    const VkFormat formats[] = { VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT,
        VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32_UINT, VK_FORMAT_R32G32_SINT };
    for (unsigned i = 0; i < COUNT(formats); ++i) {
        VkFormatProperties fp;
        VkFormatFeatureFlags need = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT |
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
            VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        if (formats[i] == VK_FORMAT_R32_UINT) need |= VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT;
        if (i < 3) need |= VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        GetPhysicalDeviceFormatProperties(physical, formats[i], &fp);
        if ((fp.optimalTilingFeatures & need) != need) {
            report->stage = "optimal image features";
            report->missing_format = formats[i];
            report->missing_flags = need & ~fp.optimalTilingFeatures;
            return 0;
        }
    }

    VkQueueFamilyProperties families[32];
    uint32_t count = COUNT(families), family = 0;
    GetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
    while (family < count && !(families[family].queueFlags & VK_QUEUE_COMPUTE_BIT)) ++family;
    report->stage = "compute queue";
    if (family == count) return 0;
    report->queue_family = family;
    report->timestamp_bits = families[family].timestampValidBits;

    float priority = 1;
    VkDeviceQueueCreateInfo queue = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority };
    VkPhysicalDeviceFeatures enabled = { .shaderStorageImageExtendedFormats = VK_TRUE };
    const char *extension = VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME;
    VkDeviceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = sync.synchronization2 ? &sync : NULL,
        .enabledExtensionCount = report->sync == PROBE_KHR ? 1u : 0u, .ppEnabledExtensionNames = &extension,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue, .pEnabledFeatures = &enabled };
    VkDevice device = VK_NULL_HANDLE;
    report->stage = "create device";
    report->result = CreateDevice(physical, &info, NULL, &device);
    if (report->result != VK_SUCCESS) return 0;
    PFN_vkDestroyDevice DestroyDevice = (PFN_vkDestroyDevice)GetDeviceProcAddr(device, "vkDestroyDevice");
    if (!DestroyDevice) {
        report->stage = "missing vkDestroyDevice";
        return 0;
    }
    struct radv_context c = {.device = device};
    RADV_FUNCTIONS(DEVICE)
    GetPhysicalDeviceMemoryProperties(physical, &c.memory);
    int completed = 0;
    if (!check_rollback(&c, report)) goto finish;
    for (unsigned i = 0; i < COUNT(inventory); ++i) {
        const struct shader *s = &inventory[i];
        struct radv_pass pass = {0};
        struct radv_resource slots[RADV_MAX_SLOTS] = {0};
        report->shader = s->name;
        report->stage = "workgroup or descriptor limit";
        if (!supports(&props.properties.limits, s)) break;
        report->stage = "compile pass";
        report->result = radv_compile(&c, s, &pass);
        if (report->result != VK_SUCCESS) break;
        ++report->pipelines;
        report->stage = "allocate pass resources";
        int ok = 0;
        for (uint32_t j = 0; j < s->count; ++j) {
            VkDeviceSize bytes = s->minimum_bytes[j] ? s->minimum_bytes[j] : 4096;
            if (i == LUMA_INDEX && j == 2) bytes = PROBE_BYTES;
            report->result = radv_allocate(&c, slots + j, s->bindings[j].descriptorType,
                s->formats[j], (VkExtent3D){PROBE_SIDE,PROBE_SIDE,1}, bytes);
            if (report->result != VK_SUCCESS) goto cleanup;
        }
        report->stage = "bind pass resources";
        if (i == LUMA_INDEX) {
            struct radv_resource invalid[3] = {slots[0], slots[1], slots[2]};
            if (radv_bind(&c, &pass, invalid, 2)) goto cleanup;
            invalid[1].format = VK_FORMAT_R32_SFLOAT;
            if (radv_bind(&c, &pass, invalid, 3)) goto cleanup;
            invalid[1] = slots[1];
            invalid[2].size = 4;
            if (radv_bind(&c, &pass, invalid, 3)) goto cleanup;
        }
        if (!radv_bind(&c, &pass, slots, s->count)) goto cleanup;
        ++report->bound_sets;
        report->bound_slots += s->count;
        if (i == LUMA_INDEX) {
            completed = probe_readback(GetDeviceProcAddr, device, &pass, slots, report);
            if (!completed) goto cleanup;
        }
        ok = 1;
cleanup:
        radv_retire(&c, &pass);
        for (uint32_t j = 0; j < s->count; ++j) radv_release(&c, slots + j);
        if (!ok || c.live) { completed = 0; break; }
    }
    if (completed && !c.live && report->bound_sets == COUNT(inventory))
        completed = probe_temporal(GetDeviceProcAddr, &c, inventory, COUNT(inventory), oracle, flow_oracle, fg_oracle, report);
#ifdef OPENFRAME_VIDEO
    if (completed && !c.live) {
        of_fsr_radv_device borrowed = {OF_FSR_VERSION,sizeof borrowed,instance,physical,device,
                                       resolve,family,report->sync};
        report->game_passed = video_game(&borrowed);
    }
#endif
finish:
    report->live_objects = c.live;
    DestroyDevice(device, NULL);
    if (!completed || c.live || c.allocated || report->bound_sets != COUNT(inventory)) return 0;
    report->stage = "pipeline and readback checks passed";
    report->shader = NULL;
    return 1;
}
