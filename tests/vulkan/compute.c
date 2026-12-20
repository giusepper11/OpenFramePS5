#include "compute.h"
#include "robust.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

enum { GROUP_SIZE = 8 };
enum { A, B, RGB, MASK, SUMMARY, STORAGE_COUNT };
enum { BLOCK_SEARCH, GLOBAL_SCORE, GLOBAL_REDUCE };
typedef char dispatch_push_constant_size[sizeof(Dispatch) == 7 * sizeof(uint32_t) ? 1 : -1];

typedef struct {
    VkBuffer handle;
    VkDeviceMemory memory;
    void *mapped;
    VkMemoryPropertyFlags flags;
} Buffer;

typedef struct {
    const uint32_t *input[2];
    uint32_t *output[3];
    size_t words[STORAGE_COUNT];
} DispatchBuffers;

struct Compute {
    VkInstance instance;
    VkDebugUtilsMessengerEXT messenger;
    VkPhysicalDevice physical;
    VkPhysicalDeviceProperties properties;
    VkPhysicalDeviceMemoryProperties memory;
    uint32_t family;
    VkDevice device;
    VkQueue queue;
    VkCommandPool command_pool;
    VkCommandBuffer cmd;
    VkFence fence;
    VkDescriptorSetLayout bindings;
    VkDescriptorPool descriptors;
    VkDescriptorSet set;
    VkPipelineLayout layout;
    VkPipeline pipelines[KERNEL_COUNT];
    Buffer upload, readback, storage[STORAGE_COUNT];
    size_t capacity;
    uint32_t storage_count;
    bool motion;
    bool validation_error;
};

static bool vk_ok(VkResult result, const char *operation)
{
    if (result == VK_SUCCESS)
        return true;
    fprintf(stderr, "%s failed (VkResult %d)\n", operation, (int)result);
    return false;
}

#define VK_OK(call) vk_ok((call), #call)

static VKAPI_ATTR VkBool32 VKAPI_CALL validation_message(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT type,
    const VkDebugUtilsMessengerCallbackDataEXT *data, void *user)
{
    Compute *compute = user;
    (void)type;
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
        compute->validation_error = true;
    fprintf(stderr, "Vulkan validation: %s\n", data->pMessage);
    return VK_FALSE;
}

static bool create_instance(Compute *compute, bool validate)
{
    const VkApplicationInfo application = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "OpenFrame Vulkan parity",
        .apiVersion = VK_API_VERSION_1_0
    };
    const VkDebugUtilsMessengerCreateInfoEXT messages = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = validation_message,
        .pUserData = compute
    };
    const VkValidationFeatureEnableEXT synchronization =
        VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    const VkValidationFeaturesEXT features = {
        .sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT,
        .pNext = &messages,
        .enabledValidationFeatureCount = 1,
        .pEnabledValidationFeatures = &synchronization
    };
    const char *layer = "VK_LAYER_KHRONOS_validation";
    const char *extensions[] = { VK_EXT_DEBUG_UTILS_EXTENSION_NAME,
                                 VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME };
    const VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = validate ? &features : NULL,
        .pApplicationInfo = &application,
        .enabledLayerCount = validate ? 1 : 0,
        .ppEnabledLayerNames = &layer,
        .enabledExtensionCount = validate ? 2 : 0,
        .ppEnabledExtensionNames = extensions
    };
    VkResult result = vkCreateInstance(&info, NULL, &compute->instance);
    if (!vk_ok(result, "vkCreateInstance")) {
        if (validate && (result == VK_ERROR_LAYER_NOT_PRESENT || result == VK_ERROR_EXTENSION_NOT_PRESENT))
            fputs("Vulkan initialization requires the Khronos validation layer and its extensions.\n", stderr);
        else
            fputs("Could not initialize a usable Vulkan implementation.\n", stderr);
        return false;
    }
    if (!validate)
        return true;
    PFN_vkCreateDebugUtilsMessengerEXT create_messenger = (PFN_vkCreateDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(compute->instance, "vkCreateDebugUtilsMessengerEXT");
    if (!create_messenger) {
        fputs("Vulkan validation messenger is unavailable.\n", stderr);
        return false;
    }
    return VK_OK(create_messenger(compute->instance, &messages, NULL, &compute->messenger));
}

static bool find_queue(VkPhysicalDevice device, uint32_t *family)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, NULL);
    VkQueueFamilyProperties *queues = calloc(count, sizeof(*queues));
    if (!queues)
        return false;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, queues);
    bool found = false;
    for (uint32_t i = 0; i < count; ++i) {
        if (queues[i].queueCount && (queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) {
            *family = i;
            found = true;
            break;
        }
    }
    free(queues);
    return found;
}

static bool create_device(Compute *compute, bool software)
{
    uint32_t count = 0;
    if (!VK_OK(vkEnumeratePhysicalDevices(compute->instance, &count, NULL)) || !count)
        goto unavailable;
    VkPhysicalDevice *devices = calloc(count, sizeof(*devices));
    if (!devices) {
        fputs("Cannot allocate the Vulkan device list.\n", stderr);
        return false;
    }
    if (VK_OK(vkEnumeratePhysicalDevices(compute->instance, &count, devices))) {
        for (uint32_t i = 0; i < count; ++i) {
            VkPhysicalDeviceProperties properties;
            vkGetPhysicalDeviceProperties(devices[i], &properties);
            if (software && properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU)
                continue;
            if (!find_queue(devices[i], &compute->family))
                continue;
            compute->physical = devices[i];
            compute->properties = properties;
            break;
        }
    }
    free(devices);
    if (!compute->physical)
        goto unavailable;

    const float priority = 1.0f;
    const VkDeviceQueueCreateInfo queue = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = compute->family, .queueCount = 1, .pQueuePriorities = &priority
    };
    const VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue
    };
    if (!VK_OK(vkCreateDevice(compute->physical, &info, NULL, &compute->device)))
        return false;
    vkGetPhysicalDeviceMemoryProperties(compute->physical, &compute->memory);
    vkGetDeviceQueue(compute->device, compute->family, 0, &compute->queue);
    return true;

unavailable:
    fprintf(stderr, "No usable %sVulkan compute device found.\n", software ? "software " : "");
    return false;
}

static bool make_buffer(Compute *compute, Buffer *buffer, VkDeviceSize size,
                        VkBufferUsageFlags usage, VkMemoryPropertyFlags required)
{
    const VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };
    VkDevice device = compute->device;
    if (!VK_OK(vkCreateBuffer(device, &info, NULL, &buffer->handle)))
        return false;
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(device, buffer->handle, &requirements);
    for (uint32_t i = 0; i < compute->memory.memoryTypeCount; ++i) {
        VkMemoryPropertyFlags flags = compute->memory.memoryTypes[i].propertyFlags;
        if (!(requirements.memoryTypeBits & (UINT32_C(1) << i)) || (flags & required) != required)
            continue;
        const VkMemoryAllocateInfo allocation = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .allocationSize = requirements.size, .memoryTypeIndex = i
        };
        buffer->flags = flags;
        if (!VK_OK(vkAllocateMemory(device, &allocation, NULL, &buffer->memory)) ||
            !VK_OK(vkBindBufferMemory(device, buffer->handle, buffer->memory, 0)))
            return false;
        return !(required & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) ||
               VK_OK(vkMapMemory(device, buffer->memory, 0, VK_WHOLE_SIZE, 0, &buffer->mapped));
    }
    fputs("No Vulkan memory type supports the parity buffer.\n", stderr);
    return false;
}

static bool load_pipeline(Compute *compute, const char *path, VkPipeline *pipeline)
{
    uint32_t *words = NULL;
    FILE *file = fopen(path, "rb");
    size_t size = 0;
    if (file) {
        long end = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
        if (end > 0 && end % 4 == 0 && fseek(file, 0, SEEK_SET) == 0) {
            size = (size_t)end;
            words = malloc(size);
            if (words && fread(words, 1, size, file) != size) {
                free(words);
                words = NULL;
            }
        }
        fclose(file);
    }
    if (!words) {
        fprintf(stderr, "Cannot read SPIR-V shader %s\n", path);
        return false;
    }
    const VkShaderModuleCreateInfo module_info = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = size, .pCode = words
    };
    VkShaderModule module;
    bool loaded = VK_OK(vkCreateShaderModule(compute->device, &module_info, NULL, &module));
    free(words);
    if (!loaded)
        return false;
    const VkComputePipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                   .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main" },
        .layout = compute->layout
    };
    loaded = VK_OK(vkCreateComputePipelines(compute->device, VK_NULL_HANDLE, 1, &info, NULL, pipeline));
    vkDestroyShaderModule(compute->device, module, NULL);
    return loaded;
}

static bool create_commands(Compute *compute)
{
    VkDevice device = compute->device;
    const VkCommandPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = compute->family
    };
    if (!VK_OK(vkCreateCommandPool(device, &pool, NULL, &compute->command_pool)))
        return false;
    const VkCommandBufferAllocateInfo allocation = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = compute->command_pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1
    };
    const VkFenceCreateInfo fence = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    return VK_OK(vkAllocateCommandBuffers(device, &allocation, &compute->cmd)) &&
           VK_OK(vkCreateFence(device, &fence, NULL, &compute->fence));
}

static bool create_bindings(Compute *compute)
{
    VkDevice device = compute->device;
    VkDescriptorSetLayoutBinding bindings[STORAGE_COUNT] = { 0 };
    for (uint32_t i = 0; i < compute->storage_count; ++i) {
        bindings[i] = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                                     1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
    }
    const VkDescriptorSetLayoutCreateInfo set = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = compute->storage_count, .pBindings = bindings
    };
    if (!VK_OK(vkCreateDescriptorSetLayout(device, &set, NULL, &compute->bindings)))
        return false;
    const VkPushConstantRange push = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Dispatch) };
    const VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &compute->bindings,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &push
    };
    const VkDescriptorPoolSize size = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, compute->storage_count };
    const VkDescriptorPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &size
    };
    if (!VK_OK(vkCreatePipelineLayout(device, &layout, NULL, &compute->layout)) ||
        !VK_OK(vkCreateDescriptorPool(device, &pool, NULL, &compute->descriptors)))
        return false;
    const VkDescriptorSetAllocateInfo allocation = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = compute->descriptors, .descriptorSetCount = 1,
        .pSetLayouts = &compute->bindings
    };
    return VK_OK(vkAllocateDescriptorSets(device, &allocation, &compute->set));
}

static bool create_buffers(Compute *compute)
{
    const VkDeviceSize size = compute->capacity * sizeof(uint32_t);
    if (size > compute->properties.limits.maxStorageBufferRange) {
        fputs("Vulkan storage buffer range is too small for parity cases.\n", stderr);
        return false;
    }
    if (!make_buffer(compute, &compute->upload, 2 * size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) ||
        !make_buffer(compute, &compute->readback, (compute->storage_count - RGB) * size,
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))
        return false;
    for (uint32_t i = 0; i < compute->storage_count; ++i) {
        VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if (i >= RGB)
            usage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        if (!make_buffer(compute, &compute->storage[i], size, usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
            return false;
    }
    return true;
}

static bool valid_motion_device(const Compute *compute)
{
    const VkPhysicalDeviceLimits *limits = &compute->properties.limits;
    if (limits->maxPerStageDescriptorStorageBuffers >= STORAGE_COUNT &&
        limits->maxDescriptorSetStorageBuffers >= STORAGE_COUNT &&
        limits->maxComputeWorkGroupCount[0] >= MOTION_CANDIDATES &&
        limits->maxComputeWorkGroupCount[1] >= BLOCKS_Y &&
        limits->maxComputeWorkGroupSize[0] >= BLOCK && limits->maxComputeWorkGroupSize[1] >= BLOCK &&
        limits->maxComputeWorkGroupInvocations >= BLOCK * BLOCK &&
        limits->maxComputeSharedMemorySize >= 511 * sizeof(uint32_t))
        return true;
    fputs("Vulkan compute limits are too small for the motion passes.\n", stderr);
    return false;
}

Compute *compute_create(size_t capacity, const char *const shaders[KERNEL_COUNT],
                        bool software, bool validate, bool motion)
{
    Compute *compute = calloc(1, sizeof(*compute));
    if (!compute) {
        fputs("Cannot allocate the Vulkan parity context.\n", stderr);
        return NULL;
    }
    compute->capacity = capacity;
    compute->storage_count = motion ? STORAGE_COUNT : SUMMARY;
    compute->motion = motion;
    if (!create_instance(compute, validate) || !create_device(compute, software) ||
        (motion && !valid_motion_device(compute)) ||
        !create_commands(compute) || !create_bindings(compute) || !create_buffers(compute))
        goto failed;
    for (int i = 0; i < KERNEL_COUNT; ++i)
        if (!load_pipeline(compute, shaders[i], &compute->pipelines[i]))
            goto failed;
    if (compute->validation_error)
        goto failed;
    const VkPhysicalDeviceProperties *properties = &compute->properties;
    printf("Vulkan device: %s (%s, API %u.%u.%u, driver 0x%08" PRIx32 ")\n",
           properties->deviceName,
           properties->deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? "software CPU" : "non-CPU device",
           VK_VERSION_MAJOR(properties->apiVersion), VK_VERSION_MINOR(properties->apiVersion),
           VK_VERSION_PATCH(properties->apiVersion), properties->driverVersion);
    printf("Vulkan synchronization validation: %s\n", validate ? "enabled" : "disabled");
    return compute;

failed:
    compute_destroy(compute);
    return NULL;
}

static void free_buffer(VkDevice device, const Buffer *buffer)
{
    if (buffer->mapped)
        vkUnmapMemory(device, buffer->memory);
    vkDestroyBuffer(device, buffer->handle, NULL);
    vkFreeMemory(device, buffer->memory, NULL);
}

bool compute_destroy(Compute *compute)
{
    VkDevice device = compute->device;
    bool success = true;
    if (device) {
        success = VK_OK(vkDeviceWaitIdle(device));
        vkDestroyCommandPool(device, compute->command_pool, NULL);
        vkDestroyFence(device, compute->fence, NULL);
        for (int i = 0; i < KERNEL_COUNT; ++i)
            vkDestroyPipeline(device, compute->pipelines[i], NULL);
        vkDestroyDescriptorPool(device, compute->descriptors, NULL);
        vkDestroyPipelineLayout(device, compute->layout, NULL);
        vkDestroyDescriptorSetLayout(device, compute->bindings, NULL);
        for (int i = 0; i < STORAGE_COUNT; ++i)
            free_buffer(device, &compute->storage[i]);
        free_buffer(device, &compute->readback);
        free_buffer(device, &compute->upload);
        vkDestroyDevice(device, NULL);
    }
    if (compute->messenger) {
        PFN_vkDestroyDebugUtilsMessengerEXT destroy_messenger = (PFN_vkDestroyDebugUtilsMessengerEXT)
            vkGetInstanceProcAddr(compute->instance, "vkDestroyDebugUtilsMessengerEXT");
        destroy_messenger(compute->instance, compute->messenger, NULL);
    }
    if (compute->instance)
        vkDestroyInstance(compute->instance, NULL);
    success = success && !compute->validation_error;
    free(compute);
    return success;
}

static uint32_t groups(uint32_t extent)
{
    return 1 + (extent - 1) / GROUP_SIZE;
}

static bool valid_axis(uint32_t extent, int32_t displacement, uint32_t group_limit)
{
    int64_t offset = displacement;
    if (offset < 0)
        offset = -offset;
    return extent && 2 * ((int64_t)extent - 1) + offset < INT32_MAX && groups(extent) <= group_limit;
}

static bool valid_range(const Compute *compute, const Dispatch *dispatch,
                        uint32_t stride, size_t words)
{
    return stride >= dispatch->width && words <= compute->capacity &&
           (uint64_t)stride * dispatch->height <= words;
}

static bool valid_dispatch(const Compute *compute, Kernel kernel, const Dispatch *d,
                           const Pixels *pixels)
{
    const uint32_t *limits = compute->properties.limits.maxComputeWorkGroupCount;
    return !compute->motion && (unsigned)kernel < KERNEL_COUNT && pixels->a && pixels->b && pixels->rgb &&
           (kernel != KERNEL_SUBPIXEL || pixels->mask) &&
           valid_axis(d->width, d->dx, limits[0]) && valid_axis(d->height, d->dy, limits[1]) &&
           valid_range(compute, d, d->stride_a, pixels->words_a) &&
           valid_range(compute, d, d->stride_b, pixels->words_b) &&
           valid_range(compute, d, d->stride_out, pixels->words_out);
}

static bool sync_mapping(VkDevice device, const Buffer *buffer, bool upload)
{
    if (buffer->flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
        return true;
    const VkMappedMemoryRange range = {
        .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory = buffer->memory, .size = VK_WHOLE_SIZE
    };
    if (upload)
        return VK_OK(vkFlushMappedMemoryRanges(device, 1, &range));
    return VK_OK(vkInvalidateMappedMemoryRanges(device, 1, &range));
}

static void write_descriptors(Compute *compute, const VkDeviceSize sizes[STORAGE_COUNT])
{
    VkDescriptorBufferInfo info[STORAGE_COUNT];
    VkWriteDescriptorSet writes[STORAGE_COUNT];
    for (uint32_t i = 0; i < compute->storage_count; ++i) {
        VkDeviceSize range = sizes[i] ? sizes[i] : sizeof(uint32_t);
        info[i] = (VkDescriptorBufferInfo){ compute->storage[i].handle, 0, range };
        writes[i] = (VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = compute->set, .dstBinding = i,
            .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &info[i]
        };
    }
    vkUpdateDescriptorSets(compute->device, compute->storage_count, writes, 0, NULL);
}

static void barrier(VkCommandBuffer cmd, VkPipelineStageFlags from, VkAccessFlags written,
                    VkPipelineStageFlags to, VkAccessFlags accessed)
{
    const VkMemoryBarrier memory = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = written, .dstAccessMask = accessed
    };
    vkCmdPipelineBarrier(cmd, from, to, 0, 1, &memory, 0, NULL, 0, NULL);
}

static void record_pass(Compute *compute, unsigned pipeline, uint32_t x, uint32_t y)
{
    vkCmdBindPipeline(compute->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, compute->pipelines[pipeline]);
    vkCmdDispatch(compute->cmd, x, y, 1);
}

static bool run_dispatch(Compute *compute, Kernel kernel, const Dispatch *dispatch,
                         const VkDeviceSize sizes[STORAGE_COUNT], VkDeviceSize slot)
{
    VkDevice device = compute->device;
    VkCommandBuffer cmd = compute->cmd;
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };
    if (!VK_OK(vkResetCommandBuffer(cmd, 0)) || !VK_OK(vkBeginCommandBuffer(cmd, &begin)))
        return false;
    for (int i = A; i <= B; ++i) {
        const VkBufferCopy copy = { i * slot, 0, sizes[i] };
        vkCmdCopyBuffer(cmd, compute->upload.handle, compute->storage[i].handle, 1, &copy);
    }
    for (uint32_t i = RGB; i < compute->storage_count; ++i)
        if (sizes[i])
            vkCmdFillBuffer(cmd, compute->storage[i].handle, 0, sizes[i], GUARD_WORD);
    barrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, compute->layout, 0, 1, &compute->set, 0, NULL);
    vkCmdPushConstants(cmd, compute->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(*dispatch), dispatch);
    if (compute->motion) {
        record_pass(compute, BLOCK_SEARCH, BLOCKS_X, BLOCKS_Y);
        record_pass(compute, GLOBAL_SCORE, MOTION_CANDIDATES, 1);
        barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        record_pass(compute, GLOBAL_REDUCE, 1, 1);
    } else {
        record_pass(compute, kernel, groups(dispatch->width), groups(dispatch->height));
    }
    /* Read back the shader writes and the sentinel words initialized by the fill. */
    barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    for (uint32_t i = RGB; i < compute->storage_count; ++i) {
        if (!sizes[i])
            continue;
        const VkBufferCopy copy = { 0, (i - RGB) * slot, sizes[i] };
        vkCmdCopyBuffer(cmd, compute->storage[i].handle, compute->readback.handle, 1, &copy);
    }
    barrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
    const VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd
    };
    return VK_OK(vkEndCommandBuffer(cmd)) && VK_OK(vkResetFences(device, 1, &compute->fence)) &&
           VK_OK(vkQueueSubmit(compute->queue, 1, &submit, compute->fence)) &&
           VK_OK(vkWaitForFences(device, 1, &compute->fence, VK_TRUE, UINT64_MAX));
}

static DispatchResult dispatch_buffers(Compute *compute, Kernel kernel, const Dispatch *dispatch,
                                       const DispatchBuffers *buffers)
{
    const size_t slot = compute->capacity * sizeof(uint32_t);
    VkDeviceSize sizes[STORAGE_COUNT];
    for (uint32_t i = 0; i < compute->storage_count; ++i)
        sizes[i] = buffers->words[i] * sizeof(uint32_t);
    for (unsigned i = A; i <= B; ++i)
        memcpy((char *)compute->upload.mapped + i * slot, buffers->input[i], (size_t)sizes[i]);
    if (!sync_mapping(compute->device, &compute->upload, true))
        return DISPATCH_FAILED;
    write_descriptors(compute, sizes);
    if (!run_dispatch(compute, kernel, dispatch, sizes, slot) || compute->validation_error ||
        !sync_mapping(compute->device, &compute->readback, false))
        return DISPATCH_FAILED;
    for (uint32_t i = RGB; i < compute->storage_count; ++i)
        if (sizes[i])
            memcpy(buffers->output[i - RGB], (const char *)compute->readback.mapped + (i - RGB) * slot,
                   (size_t)sizes[i]);
    return DISPATCH_OK;
}

DispatchResult compute_dispatch(Compute *compute, Kernel kernel,
                                const Dispatch *dispatch, const Pixels *pixels)
{
    if (!valid_dispatch(compute, kernel, dispatch, pixels))
        return DISPATCH_INVALID;
    const DispatchBuffers buffers = {
        { pixels->a, pixels->b }, { pixels->rgb, pixels->mask },
        { pixels->words_a, pixels->words_b, pixels->words_out,
          kernel == KERNEL_SUBPIXEL ? pixels->words_out : 0 }
    };
    return dispatch_buffers(compute, kernel, dispatch, &buffers);
}

DispatchResult compute_motion(Compute *compute, const Dispatch *dispatch, const MotionBuffers *motion)
{
    if (!compute->motion || dispatch->width != WIDTH || dispatch->height != HEIGHT ||
        !motion->a || !motion->b || !motion->blocks || !motion->candidates || !motion->summary ||
        !valid_range(compute, dispatch, dispatch->stride_a, motion->words_a) ||
        !valid_range(compute, dispatch, dispatch->stride_b, motion->words_b) ||
        motion->words_blocks < BLOCKS_X * BLOCKS_Y * BLOCK_WORDS ||
        motion->words_candidates < MOTION_CANDIDATES * CANDIDATE_WORDS ||
        motion->words_summary < SUMMARY_WORDS || motion->words_blocks > compute->capacity ||
        motion->words_candidates > compute->capacity || motion->words_summary > compute->capacity)
        return DISPATCH_INVALID;
    const DispatchBuffers buffers = {
        { motion->a, motion->b }, { motion->blocks, motion->candidates, motion->summary },
        { motion->words_a, motion->words_b, motion->words_blocks, motion->words_candidates, motion->words_summary }
    };
    return dispatch_buffers(compute, KERNEL_COUNT, dispatch, &buffers);
}
