// One synchronous offscreen dispatch. The Node driver supplies a verified
// module, descriptor records and tightly packed initial data on stdin.
#include <vulkan/vulkan.hpp>
#include <iostream>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace vk;
using Stage = PipelineStageFlagBits;
using Access = AccessFlagBits;
using Layout = ImageLayout;
using Type = DescriptorType;

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

uint32_t word() {
    uint32_t value;
    require(bool(std::cin.read(reinterpret_cast<char *>(&value), 4)), "short dispatch header");
    return value;
}

struct Resource {
    UniqueDeviceMemory stagingMemory, imageMemory;
    UniqueBuffer buffer;
    UniqueImage image;
    UniqueImageView view;
    DescriptorBufferInfo bufferInfo;
    DescriptorImageInfo imageInfo;
    BufferImageCopy region;
    uint32_t bytes = 0;
    bool output = false;
};

void dispatch() {
    const auto length = word();
    require(length && length <= 16 * 1024 * 1024 && length % 4 == 0, "bad module length");
    std::vector<uint32_t> code(length / 4);
    require(bool(std::cin.read(reinterpret_cast<char *>(code.data()), length)), "short SPIR-V");
    const auto gx = word(), gy = word(), gz = word(), count = word();
    require(count && count <= 64, "bad descriptor count");

    ApplicationInfo app("OpenFrame host", 1, nullptr, 0, VK_API_VERSION_1_2);
    auto instance = createInstanceUnique(InstanceCreateInfo({}, &app));
    const auto devices = instance->enumeratePhysicalDevices();
    require(!devices.empty(), "no Vulkan device");
    auto gpu = devices.front();
    const auto props = gpu.getProperties();
    require(props.apiVersion >= VK_API_VERSION_1_2, "Vulkan 1.2 required");
    const auto &limits = props.limits;
    require(gx && gy && gz && gx <= limits.maxComputeWorkGroupCount[0] &&
            gy <= limits.maxComputeWorkGroupCount[1] && gz <= limits.maxComputeWorkGroupCount[2],
            "unsupported dispatch dimensions");
    const auto families = gpu.getQueueFamilyProperties();
    uint32_t family = 0;
    while (family < families.size() && !(families[family].queueFlags & QueueFlagBits::eCompute)) ++family;
    require(family < families.size(), "no compute queue");
    float priority = 1;
    DeviceQueueCreateInfo queueInfo({}, family, 1, &priority);
    PhysicalDeviceFeatures features{};
    features.shaderStorageImageExtendedFormats = gpu.getFeatures().shaderStorageImageExtendedFormats;
    features.shaderStorageImageReadWithoutFormat = gpu.getFeatures().shaderStorageImageReadWithoutFormat;
    features.shaderStorageImageWriteWithoutFormat = gpu.getFeatures().shaderStorageImageWriteWithoutFormat;
    features.robustBufferAccess = gpu.getFeatures().robustBufferAccess;
    PhysicalDeviceSubgroupProperties subgroup;
    PhysicalDeviceProperties2 properties;
    properties.pNext = &subgroup;
    gpu.getProperties2(&properties);
    auto checkGroup = [&](SubgroupFeatureFlagBits operation) {
        require(bool(subgroup.supportedStages & ShaderStageFlagBits::eCompute) &&
                bool(subgroup.supportedOperations & operation), "unsupported compute subgroup operation");
    };
    // Inspect the validated module's OpCapability and LocalSize instructions.
    for (size_t i = 5; i < code.size();) {
        const auto n = code[i] >> 16, op = code[i] & 65535u;
        require(n && i + n <= code.size(), "invalid instruction");
        if (op == 17 && n == 2) {
            switch (code[i+1]) {
            case 1: case 50: break; // Shader, ImageQuery
            case 49: require(features.shaderStorageImageExtendedFormats, "extended formats required"); break;
            case 55: require(features.shaderStorageImageReadWithoutFormat, "untyped image read required"); break;
            case 56: require(features.shaderStorageImageWriteWithoutFormat, "untyped image write required"); break;
            case 61: checkGroup(SubgroupFeatureFlagBits::eBasic); break;
            case 63: checkGroup(SubgroupFeatureFlagBits::eArithmetic); break;
            case 68: checkGroup(SubgroupFeatureFlagBits::eQuad); break;
            default: throw std::runtime_error("unreviewed SPIR-V capability");
            }
        }
        if (op == 16 && n == 6 && code[i+2] == 17) {
            uint64_t total = 1;
            for (int j = 0; j < 3; ++j) {
                require(code[i+3+j] <= limits.maxComputeWorkGroupSize[j], "workgroup too large");
                total *= code[i+3+j];
            }
            require(total <= limits.maxComputeWorkGroupInvocations, "too many workgroup invocations");
        }
        i += n;
    }
    auto device = gpu.createDeviceUnique(DeviceCreateInfo({}, queueInfo, {}, {}, &features));
    auto queue = device->getQueue(family, 0);
    auto memory = gpu.getMemoryProperties();
    auto allocate = [&](MemoryRequirements req, MemoryPropertyFlags flags) {
        for (uint32_t i = 0; i < memory.memoryTypeCount; ++i)
            if ((req.memoryTypeBits & (1u << i)) && (memory.memoryTypes[i].propertyFlags & flags) == flags)
                return device->allocateMemoryUnique({req.size, i});
        throw std::runtime_error("no suitable memory type");
    };

    auto module = device->createShaderModuleUnique({{}, length, code.data()});
    auto pool = device->createCommandPoolUnique({{}, family});
    auto commands = device->allocateCommandBuffersUnique({*pool, CommandBufferLevel::ePrimary, 1});
    auto &cmd = commands.front();
    cmd->begin(CommandBufferBeginInfo{});
    ImageSubresourceRange range(ImageAspectFlagBits::eColor, 0, 1, 0, 1);
    auto transition = [&](Image image, Layout before, Layout after, Stage src, Stage dst,
                          AccessFlags from, AccessFlags to) {
        ImageMemoryBarrier barrier(from, to, before, after, VK_QUEUE_FAMILY_IGNORED,
                                   VK_QUEUE_FAMILY_IGNORED, image, range);
        cmd->pipelineBarrier(src, dst, {}, {}, {}, barrier);
    };
    SamplerCreateInfo samplerInfo;
    samplerInfo.setMagFilter(Filter::eLinear).setMinFilter(Filter::eLinear)
        .setAddressModeU(SamplerAddressMode::eClampToEdge).setAddressModeV(SamplerAddressMode::eClampToEdge)
        .setAddressModeW(SamplerAddressMode::eClampToEdge).setMaxLod(VK_LOD_CLAMP_NONE);
    auto sampler = device->createSamplerUnique(samplerInfo);
    std::vector<Resource> resources(count);
    std::vector<DescriptorSetLayoutBinding> bindings;
    std::vector<DescriptorPoolSize> sizes;
    std::vector<WriteDescriptorSet> writes;
    for (auto &r : resources) {
        const auto slot = word(), kind = word(), width = word(), height = word(), format = word();
        const auto levels = word();
        r.bytes = word();
        require(kind <= 4, "unknown descriptor");
        const Type types[] = {Type::eSampledImage, Type::eStorageImage, Type::eUniformBuffer,
                              Type::eStorageBuffer, Type::eSampler};
        auto type = types[kind];
        bindings.emplace_back(slot, type, 1, ShaderStageFlagBits::eCompute);
        sizes.emplace_back(type, 1);
        writes.emplace_back(DescriptorSet{}, slot, 0, 1, type, &r.imageInfo, &r.bufferInfo);
        if (type == Type::eSampler) {
            r.imageInfo.sampler = *sampler;
            continue;
        }
        require(r.bytes && r.bytes <= 64 * 1024 * 1024, "bad resource size");
        r.output = kind == 1 || kind == 3;
        auto usage = BufferUsageFlagBits::eTransferSrc | BufferUsageFlagBits::eTransferDst;
        if (kind == 2) usage |= BufferUsageFlagBits::eUniformBuffer;
        if (kind == 3) usage |= BufferUsageFlagBits::eStorageBuffer;
        r.buffer = device->createBufferUnique({{}, r.bytes, usage});
        r.stagingMemory = allocate(device->getBufferMemoryRequirements(*r.buffer),
            MemoryPropertyFlagBits::eHostVisible | MemoryPropertyFlagBits::eHostCoherent);
        device->bindBufferMemory(*r.buffer, *r.stagingMemory, 0);
        auto ptr = device->mapMemory(*r.stagingMemory, 0, r.bytes);
        std::cin.read(static_cast<char *>(ptr), r.bytes);
        device->unmapMemory(*r.stagingMemory);
        require(bool(std::cin), "short resource");
        r.bufferInfo = DescriptorBufferInfo(*r.buffer, 0, r.bytes);
        if (kind >= 2) continue;

        const Format formats[] = {Format::eR32Sfloat, Format::eR32G32Sfloat,
            Format::eR32G32B32A32Sfloat, Format::eR32Uint, Format::eR32G32Sint};
        const unsigned stride[] = {4, 8, 16, 4, 8};
        require(format < 5 && width && height && width <= limits.maxImageDimension2D &&
                height <= limits.maxImageDimension2D && levels && levels <= 16 &&
                (std::max(width, height) >> (levels - 1)) && (!r.output || levels == 1),
                "invalid image layout");
        range.levelCount = levels;
        std::vector<BufferImageCopy> regions;
        uint64_t offset = 0;
        for (uint32_t level = 0; level < levels; ++level) {
            Extent3D size(std::max(1u, width >> level), std::max(1u, height >> level), 1);
            regions.emplace_back(offset, 0, 0, ImageSubresourceLayers(ImageAspectFlagBits::eColor,
                                 level, 0, 1), Offset3D{}, size);
            offset += uint64_t(size.width)*size.height*stride[format];
        }
        require(offset == r.bytes, "bad mip chain size");
        auto fmt = formats[format];
        auto support = gpu.getFormatProperties(fmt).optimalTilingFeatures;
        auto needed = FormatFeatureFlagBits::eTransferSrc | FormatFeatureFlagBits::eTransferDst |
            (r.output ? FormatFeatureFlagBits::eStorageImage : FormatFeatureFlagBits::eSampledImage);
        require((support & needed) == needed, "unsupported image format");
        auto flags = ImageUsageFlagBits::eTransferSrc | ImageUsageFlagBits::eTransferDst |
            (r.output ? ImageUsageFlagBits::eStorage : ImageUsageFlagBits::eSampled);
        Extent3D extent(width, height, 1);
        r.image = device->createImageUnique({{}, ImageType::e2D, fmt, extent, levels, 1,
                                             SampleCountFlagBits::e1, ImageTiling::eOptimal, flags});
        r.imageMemory = allocate(device->getImageMemoryRequirements(*r.image), {});
        device->bindImageMemory(*r.image, *r.imageMemory, 0);
        r.view = device->createImageViewUnique({{}, *r.image, ImageViewType::e2D, fmt, {}, range});
        r.imageInfo = DescriptorImageInfo({}, *r.view, Layout::eGeneral);
        r.region = BufferImageCopy(0, 0, 0, {ImageAspectFlagBits::eColor, 0, 0, 1}, {}, extent);
        transition(*r.image, Layout::eUndefined, Layout::eTransferDstOptimal,
                   Stage::eTopOfPipe, Stage::eTransfer, {}, Access::eTransferWrite);
        cmd->copyBufferToImage(*r.buffer, *r.image, Layout::eTransferDstOptimal, regions);
        transition(*r.image, Layout::eTransferDstOptimal, Layout::eGeneral, Stage::eTransfer,
                   Stage::eComputeShader, Access::eTransferWrite, Access::eShaderRead | Access::eShaderWrite);
    }

    auto layout = device->createDescriptorSetLayoutUnique({{}, bindings});
    auto descriptors = device->createDescriptorPoolUnique({{}, 1, sizes});
    auto set = device->allocateDescriptorSets({*descriptors, *layout}).front();
    for (auto &write : writes) write.dstSet = set;
    device->updateDescriptorSets(writes, {});
    auto pipelineLayout = device->createPipelineLayoutUnique({{}, *layout});
    PipelineShaderStageCreateInfo stage({}, ShaderStageFlagBits::eCompute, *module, "CS");
    auto pipeline = device->createComputePipelineUnique({}, {{}, stage, *pipelineLayout}).value;
    cmd->bindPipeline(PipelineBindPoint::eCompute, *pipeline);
    cmd->bindDescriptorSets(PipelineBindPoint::eCompute, *pipelineLayout, 0, set, {});
    cmd->dispatch(gx, gy, gz);
    range.levelCount = 1;
    for (auto &r : resources) {
        if (!r.output || !r.image) continue;
        transition(*r.image, Layout::eGeneral, Layout::eTransferSrcOptimal, Stage::eComputeShader,
                   Stage::eTransfer, Access::eShaderWrite, Access::eTransferRead);
        cmd->copyImageToBuffer(*r.image, Layout::eTransferSrcOptimal, *r.buffer, r.region);
    }
    MemoryBarrier host(Access::eTransferWrite | Access::eShaderWrite, Access::eHostRead);
    cmd->pipelineBarrier(Stage::eTransfer | Stage::eComputeShader, Stage::eHost, {}, host, {}, {});
    cmd->end();
    auto fence = device->createFenceUnique({});
    queue.submit(SubmitInfo({}, {}, *cmd), *fence);
    require(device->waitForFences(*fence, true, UINT64_MAX) == Result::eSuccess, "completion failed");
    for (auto &r : resources) {
        if (!r.output) continue;
        auto data = device->mapMemory(*r.stagingMemory, 0, r.bytes);
        std::cout.write(static_cast<char *>(data), r.bytes);
        device->unmapMemory(*r.stagingMemory);
    }
    require(bool(std::cout), "readback failed");
}
} // namespace

int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    try {
        dispatch();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
