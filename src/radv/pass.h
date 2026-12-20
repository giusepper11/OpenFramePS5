/* Private C99 Vulkan compute backend. The caller owns device and queue lifetime. */
#ifndef OPENFRAME_RADV_PASS_H
#define OPENFRAME_RADV_PASS_H
#include <vulkan/vulkan_core.h>

/* Storage precision for the synchronous viewers' display colors only.
 * OF_COLOR and FG_PREVIOUS rotate. OUTPUT and FG_RESULT share storage.
 * The paired shader inventory must declare the corresponding UAV formats. */
#ifdef SP_FP16
#define RADV_DISPLAY_COLOR VK_FORMAT_R16G16B16A16_SFLOAT
#else
#define RADV_DISPLAY_COLOR VK_FORMAT_R32G32B32A32_SFLOAT
#endif

enum { RADV_MAX_SLOTS = 32 };
struct shader {
    const char *name;
    const uint32_t *code;
    size_t bytes;
    const VkDescriptorSetLayoutBinding *bindings;
    uint32_t count, local[3];
    const VkFormat *formats;
    const uint32_t *minimum_bytes;
};

#define RADV_FUNCTIONS(F) \
    F(CreateBuffer) F(DestroyBuffer) F(GetBufferMemoryRequirements) F(BindBufferMemory) \
    F(CreateImage) F(DestroyImage) F(GetImageMemoryRequirements) F(BindImageMemory) \
    F(CreateImageView) F(DestroyImageView) F(AllocateMemory) F(FreeMemory) \
    F(CreateSampler) F(DestroySampler) F(CreateDescriptorPool) F(DestroyDescriptorPool) \
    F(AllocateDescriptorSets) F(UpdateDescriptorSets) F(CreateShaderModule) F(DestroyShaderModule) \
    F(CreateDescriptorSetLayout) F(DestroyDescriptorSetLayout) F(CreatePipelineLayout) \
    F(DestroyPipelineLayout) F(CreateComputePipelines) F(DestroyPipeline)

struct radv_resource;
struct radv_context {
    VkDevice device;
    VkPhysicalDeviceMemoryProperties memory;
#define FIELD(name) PFN_vk##name name;
    RADV_FUNCTIONS(FIELD)
#undef FIELD
    unsigned live, clients;
    VkDeviceSize allocated, peak;
    /* Zero limit preserves normal allocation. Imported memory is separate. */
    VkDeviceSize limit, denied;
#ifdef OF_FG_EMBEDDED
    int measure, borrow_inputs;
    void *user;
    VkResult (*allocate)(void *, const VkMemoryRequirements *, uint32_t, int,
                         VkDeviceMemory *, VkDeviceSize *);
    void (*release)(void *, VkDeviceMemory, VkDeviceSize);
#endif
#ifdef SP_PROFILE
    void (*observe_bind)(void *, const char *, const struct radv_resource *, uint32_t);
    void *bind_user;
#endif
    uint64_t gpu_ns;
#ifdef SP_PROFILE
    void *profile_user;
    void (*profile_end)(void *, VkCommandBuffer, const char *, unsigned);
#endif
};

/* Optional recording observer. Names must outlive the measured section. */
#ifdef SP_PROFILE
static inline void radv_profile_end(struct radv_context *c, VkCommandBuffer cmd,
                                    const char *name, unsigned level)
{
    if (c->profile_end) c->profile_end(c->profile_user, cmd, name, level);
}
#else
#define radv_profile_end(c, cmd, name, level) ((void)0)
#endif

struct radv_resource {
    VkDeviceMemory memory;
    VkImage image;
    VkImageView view;
    VkBuffer buffer;
    VkSampler sampler;
    VkDescriptorType type;
    VkFormat format;
    VkDeviceSize size, allocation_bytes;
#ifdef OF_FG_EMBEDDED
    VkDeviceSize offset;
#endif
    VkExtent3D extent;
    VkImageLayout sampled_layout;
};

struct radv_pass {
    VkDescriptorSetLayout slots;
    VkPipelineLayout layout;
    VkPipeline pipeline;
    VkDescriptorPool pool;
    VkDescriptorSet set;
    const struct shader *shader;
};

struct barriers {
    PFN_vkCmdPipelineBarrier legacy;
    PFN_vkCmdPipelineBarrier2 modern;
};

void radv_dependency(struct barriers fn, VkCommandBuffer cmd);
void radv_transition(struct barriers fn, VkCommandBuffer cmd, VkImage image,
                     VkImageLayout before, VkImageLayout after,
                     VkPipelineStageFlags src, VkAccessFlags from,
                     VkPipelineStageFlags dst, VkAccessFlags to);

/* Create into empty storage. On failure no ownership is transferred.
 * Bind in reflection order. Retire submitted work before release or rebinding. */
VkResult radv_allocate(struct radv_context *c, struct radv_resource *out,
                       VkDescriptorType type, VkFormat format, VkExtent3D extent, VkDeviceSize bytes);
VkResult radv_mip_chain(struct radv_context *c, struct radv_resource *out,
                        VkExtent3D extent, VkFormat format, uint32_t levels);
void radv_release(struct radv_context *c, struct radv_resource *r);
VkResult radv_compile_sets(struct radv_context *c, const struct shader *s, struct radv_pass *out,
                           uint32_t count, VkDescriptorSet *sets);
VkResult radv_compile(struct radv_context *c, const struct shader *s, struct radv_pass *out);
int radv_bind(struct radv_context *c, const struct radv_pass *p,
              const struct radv_resource *resources, uint32_t count);
void radv_retire(struct radv_context *c, struct radv_pass *p);
#endif
