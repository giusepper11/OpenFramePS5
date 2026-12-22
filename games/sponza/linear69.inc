/* Import the presenter's two direct-memory allocations as color attachments.
 * No CPU mapping, detiling pass or intermediate transfer. */
extern void *endpoint69(unsigned slot);
static int linear69(sp_renderer *r,struct image *im,unsigned slot)
{
    const VkExternalMemoryHandleTypeFlagBits kind=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
    const VkFormat format=VK_FORMAT_R16G16B16A16_SFLOAT;
    const VkDeviceSize bytes=64ull*1024*1024;
    void *base=endpoint69(slot);
    PFN_vkGetMemoryHostPointerPropertiesEXT properties=(PFN_vkGetMemoryHostPointerPropertiesEXT)
        RESOLVE(r->instance,"vkGetMemoryHostPointerPropertiesEXT");
    PFN_vkGetImageSubresourceLayout layout=(PFN_vkGetImageSubresourceLayout)
        RESOLVE(r->instance,"vkGetImageSubresourceLayout");
    if (!base || !properties || !layout || !r->import_host ||
        r->extent.width!=3840 || r->extent.height!=2160) return 0;
    VkFormatProperties fmt;
    r->vkGetPhysicalDeviceFormatProperties(r->gpu,format,&fmt);
#ifdef LAB_TILED71
    VkImageTiling tiling=VK_IMAGE_TILING_OPTIMAL;
    if (!(fmt.optimalTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT) ||
        (r->blend && !(fmt.optimalTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT))) return 0;
#else
    VkImageTiling tiling=VK_IMAGE_TILING_LINEAR;
    if (!(fmt.linearTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT) ||
        (r->blend && !(fmt.linearTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT))) return 0;
#endif
    VkExternalMemoryImageCreateInfo external={TYPE(EXTERNAL_MEMORY_IMAGE_CREATE_INFO),.handleTypes=kind};
    VkImageCreateInfo ci={TYPE(IMAGE_CREATE_INFO),.pNext=&external,.imageType=VK_IMAGE_TYPE_2D,
        .format=format,.extent={3840,2160,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,
        .tiling=tiling,.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT};
    CHECK(r->vkCreateImage(r->device,&ci,NULL,&im->handle));
#ifndef LAB_TILED71
    VkImageSubresource sub={VK_IMAGE_ASPECT_COLOR_BIT,0,0};
    VkSubresourceLayout info;
    layout(r->device,im->handle,&sub,&info);
    if (info.offset || info.rowPitch!=30720 || info.size>bytes || info.size<30720*2160) return 0;
#endif
    VkMemoryRequirements req;
    r->vkGetImageMemoryRequirements(r->device,im->handle,&req);
#ifdef LAB_TILED71
    /* Only the pinned PS5 RADV build with matching Lab 69 sample signatures. */
    if (req.size<30ull*34*65536) return 0;
#endif
    VkMemoryHostPointerPropertiesEXT props={TYPE(MEMORY_HOST_POINTER_PROPERTIES_EXT)};
    CHECK(properties(r->device,kind,base,&props));
    uint32_t bits=req.memoryTypeBits&props.memoryTypeBits;
    if (!bits || req.size>bytes || (uintptr_t)base%req.alignment) return 0;
    VkImportMemoryHostPointerInfoEXT host={TYPE(IMPORT_MEMORY_HOST_POINTER_INFO_EXT),
        .handleType=kind,.pHostPointer=base};
    VkMemoryAllocateInfo ai={TYPE(MEMORY_ALLOCATE_INFO),.pNext=&host,.allocationSize=bytes};
    while (!(bits&1)) { bits>>=1; ai.memoryTypeIndex++; }
    CHECK(r->vkAllocateMemory(r->device,&ai,NULL,&im->memory));
    CHECK(r->vkBindImageMemory(r->device,im->handle,im->memory,0));
    VkImageViewCreateInfo vi={TYPE(IMAGE_VIEW_CREATE_INFO),.image=im->handle,.format=format,
        .viewType=VK_IMAGE_VIEW_TYPE_2D,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    CHECK(r->vkCreateImageView(r->device,&vi,NULL,&im->view));
    return 1;
}
