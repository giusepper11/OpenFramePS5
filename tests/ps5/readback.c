#define VK_NO_PROTOTYPES
#include "readback.h"

enum { SIDE = PROBE_SIDE, PIXELS = SIDE * SIDE, UPLOAD = 256, DOWNLOAD = UPLOAD + PIXELS * 16};

void probe_host_visibility(struct barriers fn, VkCommandBuffer cmd)
{
    if (fn.modern) {
        VkMemoryBarrier2 barrier = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT, .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT, .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT };
        VkDependencyInfo dependency = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1, .pMemoryBarriers = &barrier };
        fn.modern(cmd, &dependency);
    } else {
        VkMemoryBarrier barrier = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT };
        fn.legacy(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                  0, 1, &barrier, 0, NULL, 0, NULL);
    }
}

#define LOAD(name) PFN_vk##name name = (PFN_vk##name)get(device, "vk" #name); \
    if (!name) { report->stage = "missing vk" #name; return 0; }
#define CHECK(name, ...) do { report->stage = "vk" #name; report->result = name(__VA_ARGS__); \
    if (report->result != VK_SUCCESS) goto cleanup; } while (0)

int probe_readback(PFN_vkGetDeviceProcAddr get, VkDevice device,
                   const struct radv_pass *pass, const struct radv_resource *resources,
                   probe_report *report)
{
    LOAD(MapMemory)
    LOAD(UnmapMemory)
    LOAD(FlushMappedMemoryRanges)
    LOAD(InvalidateMappedMemoryRanges)
    LOAD(CreateCommandPool)
    LOAD(DestroyCommandPool)
    LOAD(AllocateCommandBuffers)
    LOAD(BeginCommandBuffer)
    LOAD(EndCommandBuffer)
    LOAD(CmdCopyBufferToImage)
    LOAD(CmdCopyImageToBuffer)
    LOAD(CmdBindPipeline)
    LOAD(CmdBindDescriptorSets)
    LOAD(CmdDispatch)
    LOAD(GetDeviceQueue)
    LOAD(CreateFence)
    LOAD(DestroyFence)
    LOAD(WaitForFences)
    LOAD(DeviceWaitIdle)

    struct barriers fn = {0};
    PFN_vkQueueSubmit2 submit2 = NULL;
    PFN_vkQueueSubmit submit = NULL;
    if (report->sync != PROBE_LEGACY) {
        int khr = report->sync == PROBE_KHR;
        fn.modern = (PFN_vkCmdPipelineBarrier2)get(device, khr ? "vkCmdPipelineBarrier2KHR" : "vkCmdPipelineBarrier2");
        submit2 = (PFN_vkQueueSubmit2)get(device, khr ? "vkQueueSubmit2KHR" : "vkQueueSubmit2");
    }
    if (!fn.modern || !submit2) {
        report->sync = PROBE_LEGACY;
        fn.modern = NULL;
        submit2 = NULL;
        fn.legacy = (PFN_vkCmdPipelineBarrier)get(device, "vkCmdPipelineBarrier");
        submit = (PFN_vkQueueSubmit)get(device, "vkQueueSubmit");
        if (!fn.legacy || !submit) { report->stage = "missing legacy synchronization"; return 0; }
    }

    int ok = 0, pending = 0;
    const VkBuffer staging = resources[2].buffer;
    const VkImage images[] = {resources[0].image, resources[1].image};
    const VkExtent3D extent = {SIDE, SIDE, 1};
    VkCommandPool commands = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    void *mapped = NULL;
    CHECK(MapMemory, device, resources[2].memory, 0, VK_WHOLE_SIZE, 0, &mapped);
    uint32_t *data = mapped;
    for (unsigned i = 0; i < PROBE_BYTES/4; ++i) data[i] = 0;
    data[0] = data[1] = SIDE;
    for (unsigned i = 0; i < PIXELS; ++i) data[UPLOAD/4 + i*4 + i%4] = 0x3f800000u;
    VkMappedMemoryRange range = { .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory = resources[2].memory, .size = VK_WHOLE_SIZE };
    CHECK(FlushMappedMemoryRanges, device, 1, &range);

    VkCommandPoolCreateInfo pool_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = report->queue_family };
    CHECK(CreateCommandPool, device, &pool_info, NULL, &commands);
    VkCommandBufferAllocateInfo cmd_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = commands, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
    VkCommandBuffer cmd;
    CHECK(AllocateCommandBuffers, device, &cmd_info, &cmd);
    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    CHECK(BeginCommandBuffer, cmd, &begin);
    VkBufferImageCopy copy = { .bufferOffset = UPLOAD,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent = extent };
    radv_transition(fn, cmd, images[0], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    CmdCopyBufferToImage(cmd, staging, images[0], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    radv_transition(fn, cmd, images[0], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
               VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    radv_transition(fn, cmd, images[1], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
               VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT);
    CmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass->pipeline);
    CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass->layout, 0, 1, &pass->set, 0, NULL);
    CmdDispatch(cmd, 1, 1, 1);
    radv_transition(fn, cmd, images[1], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
               VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    copy.bufferOffset = DOWNLOAD;
    CmdCopyImageToBuffer(cmd, images[1], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging, 1, &copy);
    probe_host_visibility(fn, cmd);
    CHECK(EndCommandBuffer, cmd);
    VkQueue queue;
    GetDeviceQueue(device, report->queue_family, 0, &queue);
    VkFenceCreateInfo fence_info = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    CHECK(CreateFence, device, &fence_info, NULL, &fence);
    if (submit2) {
        VkCommandBufferSubmitInfo command = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = cmd, .deviceMask = 1 };
        VkSubmitInfo2 batch = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .commandBufferInfoCount = 1, .pCommandBufferInfos = &command };
        CHECK(submit2, queue, 1, &batch, fence);
    } else {
        VkSubmitInfo batch = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .commandBufferCount = 1, .pCommandBuffers = &cmd };
        CHECK(submit, queue, 1, &batch, fence);
    }
    pending = 1;
    CHECK(WaitForFences, device, 1, &fence, VK_TRUE, UINT64_MAX);
    pending = 0;
    CHECK(InvalidateMappedMemoryRanges, device, 1, &range);
    report->stage = "luma mismatch";
    const uint32_t expected[] = {54, 182, 18, 0};
    for (unsigned i = 0; i < PIXELS; ++i) {
        report->expected = expected[i%4];
        report->observed = data[DOWNLOAD/4+i];
        if (report->expected != report->observed) goto cleanup;
        ++report->pixels_checked;
    }
    ok = 1;
cleanup:
    if (pending) DeviceWaitIdle(device);
    if (fence) DestroyFence(device, fence, NULL);
    if (commands) DestroyCommandPool(device, commands, NULL);
    if (mapped) UnmapMemory(device, resources[2].memory);
    return ok;
}
