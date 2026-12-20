#define VK_NO_PROTOTYPES
#include "pass.h"
#include "budget.h"

/* Failed single-object creates may leave their output undefined. Publish
 * handles only after success. Pool destruction also frees its descriptor set. */
#define CREATE(name, info, field) do { \
    result = c->Create##name(c->device, &(info), NULL, &(field)); \
    if (result != VK_SUCCESS) { (field) = VK_NULL_HANDLE; goto fail; } \
    ++c->live; \
} while (0)
#define DROP(name, field) do { if (field) { \
    c->Destroy##name(c->device, field, NULL); --c->live; \
} } while (0)

void radv_release(struct radv_context *c, struct radv_resource *r)
{
    DROP(Sampler, r->sampler);
    DROP(ImageView, r->view);
    DROP(Image, r->image);
    DROP(Buffer, r->buffer);
    if (r->memory) {
#ifdef OF_FG_EMBEDDED
        if (c->release) c->release(c->user,r->memory,r->offset);
        else
#endif
            c->FreeMemory(c->device, r->memory, NULL);
        c->allocated -= r->allocation_bytes;
        --c->live;
    }
    *r = (struct radv_resource){0};
}

static VkResult allocate(struct radv_context *c, struct radv_resource *out,
                       VkDescriptorType type, VkFormat format, VkExtent3D extent, VkDeviceSize bytes, uint32_t levels)
{
    struct radv_resource r = {.type = type, .format = format, .size = bytes, .extent = extent};
    VkResult result;
    VkMemoryRequirements req;
    VkMemoryPropertyFlags flags = 0;
    if (type == VK_DESCRIPTOR_TYPE_SAMPLER) {
        VkSamplerCreateInfo info = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
            .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR, .maxLod = VK_LOD_CLAMP_NONE,
            .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE };
        CREATE(Sampler, info, r.sampler);
        *out = r;
        return VK_SUCCESS;
    }
    if (type == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
        if (!extent.width || !extent.height || extent.depth != 1 || !format)
            return VK_ERROR_INITIALIZATION_FAILED;
        VkImageCreateInfo info = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = extent, .mipLevels = levels,
            .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
                     VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT };
        /* An sRGB blit destination cannot be a storage image. */
        if (type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE && format == VK_FORMAT_B8G8R8A8_SRGB)
            info.usage &= ~VK_IMAGE_USAGE_STORAGE_BIT;
        CREATE(Image, info, r.image);
        c->GetImageMemoryRequirements(c->device, r.image, &req);
    } else {
        if (!bytes || (type != VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER && type != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER))
            return VK_ERROR_INITIALIZATION_FAILED;
        VkBufferCreateInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = bytes,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                (type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT :
                                                             VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) };
        CREATE(Buffer, info, r.buffer);
        c->GetBufferMemoryRequirements(c->device, r.buffer, &req);
        flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    }
    uint32_t index = 0;
    for (; index < c->memory.memoryTypeCount; ++index)
        if ((req.memoryTypeBits & (1u << index)) &&
            (c->memory.memoryTypes[index].propertyFlags & flags) == flags) break;
    if (index == c->memory.memoryTypeCount) { result = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    VkMemoryAllocateInfo alloc = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size, .memoryTypeIndex = index };
    if (!radv_budget_fits(c->limit,c->allocated,req.size)) {
        c->denied = req.size;
        result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        goto fail;
    }
    VkDeviceSize offset = 0;
#ifdef OF_FG_EMBEDDED
    if (c->measure) {
        c->allocated += req.size;
        radv_release(c,&r);
        return VK_SUCCESS;
    }
    if (c->allocate) {
        result = c->allocate(c->user,&req,index,!!r.image,&r.memory,&offset);
        if (result == VK_SUCCESS && (!r.memory || offset % req.alignment)) {
            if (r.memory) c->release(c->user,r.memory,offset);
            result = VK_ERROR_INITIALIZATION_FAILED;
        }
        r.offset = offset;
    } else
#endif
        result = c->AllocateMemory(c->device, &alloc, NULL, &r.memory);
    if (result != VK_SUCCESS) { r.memory = VK_NULL_HANDLE; goto fail; }
    ++c->live;
    r.allocation_bytes = alloc.allocationSize;
    c->allocated += r.allocation_bytes;
    if (c->allocated > c->peak) c->peak = c->allocated;
    if (r.image) {
        result = c->BindImageMemory(c->device, r.image, r.memory, offset);
        if (result != VK_SUCCESS) goto fail;
        VkImageViewCreateInfo view = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = r.image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1} };
        CREATE(ImageView, view, r.view);
    } else {
        result = c->BindBufferMemory(c->device, r.buffer, r.memory, offset);
        if (result != VK_SUCCESS) goto fail;
    }
    *out = r;
    return VK_SUCCESS;
fail:
    radv_release(c, &r);
    return result;
}

VkResult radv_allocate(struct radv_context *c, struct radv_resource *out,
                       VkDescriptorType type, VkFormat format, VkExtent3D extent, VkDeviceSize bytes)
{
    return allocate(c, out, type, format, extent, bytes, 1);
}

VkResult radv_mip_chain(struct radv_context *c, struct radv_resource *out,
                        VkExtent3D extent, VkFormat format, uint32_t levels)
{
    return allocate(c, out, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, format, extent, 0, levels);
}

void radv_retire(struct radv_context *c, struct radv_pass *p)
{
    DROP(DescriptorPool, p->pool);
    DROP(Pipeline, p->pipeline);
    DROP(PipelineLayout, p->layout);
    DROP(DescriptorSetLayout, p->slots);
    *p = (struct radv_pass){0};
}

VkResult radv_compile(struct radv_context *c, const struct shader *s, struct radv_pass *out)
{
    VkDescriptorSet set;
    return radv_compile_sets(c, s, out, 1, &set);
}

VkResult radv_compile_sets(struct radv_context *c, const struct shader *s, struct radv_pass *out,
                           uint32_t count, VkDescriptorSet *sets)
{
#ifdef OF_FG_EMBEDDED
    if (c->measure) return VK_SUCCESS;
#endif
    VkDescriptorSetLayout layouts[RADV_MAX_SLOTS];
    if (!count || count > RADV_MAX_SLOTS || !sets) return VK_ERROR_INITIALIZATION_FAILED;
    struct radv_pass p = {.shader = s};
    VkShaderModule module = VK_NULL_HANDLE;
    VkResult result;
    VkDescriptorPoolSize sizes[RADV_MAX_SLOTS];
    if (!s->count || s->count > RADV_MAX_SLOTS) return VK_ERROR_INITIALIZATION_FAILED;
    for (uint32_t i = 0; i < s->count; ++i) {
        if (s->bindings[i].descriptorCount != 1) return VK_ERROR_INITIALIZATION_FAILED;
        sizes[i] = (VkDescriptorPoolSize){s->bindings[i].descriptorType, count};
    }
    VkShaderModuleCreateInfo shader = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = s->bytes, .pCode = s->code };
    VkDescriptorSetLayoutCreateInfo descriptors = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = s->count, .pBindings = s->bindings };
    VkPipelineLayoutCreateInfo mapping = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &p.slots };
    CREATE(ShaderModule, shader, module);
    CREATE(DescriptorSetLayout, descriptors, p.slots);
    CREATE(PipelineLayout, mapping, p.layout);
    VkComputePipelineCreateInfo compute = { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "CS" },
        .layout = p.layout };
    result = c->CreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &compute, NULL, &p.pipeline);
    if (p.pipeline) ++c->live;
    if (result != VK_SUCCESS) goto fail;
    VkDescriptorPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = count, .poolSizeCount = s->count, .pPoolSizes = sizes };
    CREATE(DescriptorPool, pool, p.pool);
    for (unsigned i = 0; i < count; ++i) layouts[i] = p.slots;
    VkDescriptorSetAllocateInfo set_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = p.pool, .descriptorSetCount = count, .pSetLayouts = layouts };
    result = c->AllocateDescriptorSets(c->device, &set_info, sets);
    if (result != VK_SUCCESS) goto fail;
    p.set = sets[0];
    DROP(ShaderModule, module);
    *out = p;
    return VK_SUCCESS;
fail:
    DROP(ShaderModule, module);
    radv_retire(c, &p);
    return result;
}

int radv_bind(struct radv_context *c, const struct radv_pass *p,
              const struct radv_resource *resources, uint32_t count)
{
    VkDescriptorBufferInfo buffers[RADV_MAX_SLOTS];
    VkDescriptorImageInfo images[RADV_MAX_SLOTS];
    VkWriteDescriptorSet writes[RADV_MAX_SLOTS];
    if (!p->set || !resources || count != p->shader->count) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        const struct radv_resource *r = resources + i;
        const VkDescriptorSetLayoutBinding *b = p->shader->bindings + i;
        if (r->type != b->descriptorType) return 0;
        writes[i] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = p->set, .dstBinding = b->binding, .descriptorCount = 1, .descriptorType = r->type };
        if (r->type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER || r->type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) {
            VkDeviceSize minimum = p->shader->minimum_bytes[i];
            if (!r->buffer || !r->size || r->size < minimum) return 0;
            buffers[i] = (VkDescriptorBufferInfo){r->buffer, 0, minimum ? minimum : r->size};
            writes[i].pBufferInfo = buffers + i;
        } else {
            VkFormat expected = p->shader->formats[i];
            /* Sampled float textures return FP32 independently of storage.
             * Storage images still require an exact shader format match. */
            if (r->type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE && expected == VK_FORMAT_R32G32B32A32_SFLOAT &&
                (r->format == VK_FORMAT_R32_SFLOAT || r->format == VK_FORMAT_R32G32_SFLOAT ||
                 r->format == RADV_DISPLAY_COLOR))
                expected = r->format;
            if (r->type == VK_DESCRIPTOR_TYPE_SAMPLER ? !r->sampler :
                (!r->view || r->format != expected)) return 0;
            images[i] = (VkDescriptorImageInfo){r->sampler, r->view,
                (r->type == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || r->sampled_layout == VK_IMAGE_LAYOUT_GENERAL) ?
                    VK_IMAGE_LAYOUT_GENERAL :
                                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            writes[i].pImageInfo = images + i;
        }
    }
    c->UpdateDescriptorSets(c->device, count, writes, 0, NULL);
#ifdef SP_PROFILE
    if (c->observe_bind) c->observe_bind(c->bind_user,p->shader->name,resources,count);
#endif
    return 1;
}

void radv_transition(struct barriers fn, VkCommandBuffer cmd, VkImage image,
                       VkImageLayout before, VkImageLayout after,
                       VkPipelineStageFlags src, VkAccessFlags from,
                       VkPipelineStageFlags dst, VkAccessFlags to)
{
    const VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1};
    if (fn.modern) {
        VkImageMemoryBarrier2 barrier = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = src, .srcAccessMask = from, .dstStageMask = dst, .dstAccessMask = to,
            .oldLayout = before, .newLayout = after, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image, .subresourceRange = range };
        VkDependencyInfo dependency = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier };
        fn.modern(cmd, &dependency);
    } else {
        VkImageMemoryBarrier barrier = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = from, .dstAccessMask = to, .oldLayout = before, .newLayout = after,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image, .subresourceRange = range };
        fn.legacy(cmd, src, dst, 0, 0, NULL, 0, NULL, 1, &barrier);
    }
}

/* Order clears, updates and dependent compute passes on the same queue. */
void radv_dependency(struct barriers fn, VkCommandBuffer cmd)
{
    VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkAccessFlags access = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    if (fn.modern) {
        VkMemoryBarrier2 barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = stage, .dstStageMask = stage, .srcAccessMask = access, .dstAccessMask = access};
        VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
        fn.modern(cmd, &info);
    } else {
        VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = access, .dstAccessMask = access};
        fn.legacy(cmd, stage, stage, 0, 1, &barrier, 0, NULL, 0, NULL);
    }
}
