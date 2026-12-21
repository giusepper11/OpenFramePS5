#ifndef OPENFRAME_IMPORT_SLOT_H
#define OPENFRAME_IMPORT_SLOT_H
#include "pass.h"

static inline int radv_import_usage(struct radv_context *c, struct radv_resource *dst, void *host, VkDeviceSize stride,
                       PFN_vkGetMemoryHostPointerPropertiesEXT query,VkBufferUsageFlags usage,VkMemoryPropertyFlags required)
{
    const VkExternalMemoryHandleTypeFlagBits kind=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
    VkMemoryHostPointerPropertiesEXT props={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
    if (query(c->device,kind,host,&props)) return 0;
    VkExternalMemoryBufferCreateInfo external={
        .sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=kind};
    VkBufferCreateInfo buffer={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=&external,
        .size=stride,.usage=usage};
    VkBuffer handle;
    if (c->CreateBuffer(c->device,&buffer,NULL,&handle)) return 0;
    ++c->live;
    *dst=(struct radv_resource){.buffer=handle,.size=stride,
        .type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
    VkMemoryRequirements req;
    c->GetBufferMemoryRequirements(c->device,handle,&req);
    uint32_t bits=req.memoryTypeBits & props.memoryTypeBits;
    for (unsigned i=0;i<c->memory.memoryTypeCount;i++)
        if ((c->memory.memoryTypes[i].propertyFlags&required)!=required) bits&=~(1u<<i);
    if (!bits || req.size>stride || (uintptr_t)host%req.alignment) return 0;
    VkImportMemoryHostPointerInfoEXT pointer={.sType=VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
        .handleType=kind,.pHostPointer=host};
    VkMemoryAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&pointer,
        .allocationSize=stride};
    while (!(bits & 1u)) { bits>>=1; alloc.memoryTypeIndex++; }
    VkDeviceMemory memory;
    if (c->AllocateMemory(c->device,&alloc,NULL,&memory)) return 0;
    ++c->live;
    /* Imported bytes belong to the caller. Exclude from the local heap. */
    dst->memory=memory;
    return c->BindBufferMemory(c->device,handle,memory,0)==VK_SUCCESS;
}

static inline int radv_import_slot(struct radv_context *c,struct radv_resource *dst,void *host,
                                  VkDeviceSize stride,PFN_vkGetMemoryHostPointerPropertiesEXT query)
{
    return radv_import_usage(c,dst,host,stride,query,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,0);
}

#endif
