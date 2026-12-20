#define VK_NO_PROTOTYPES
#include <stddef.h>
#include "present.h"
#include "of_present.h"

static const VkDescriptorSetLayoutBinding bindings[]={
    {0,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
    {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
    {2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
#ifdef SP_COMPACT_GUARD
    {3,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
    {4,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
#ifdef SP_COMPACT_PAIR
    {5,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
#endif
#endif
};
enum { PRESENT_COUNT=sizeof bindings/sizeof bindings[0] };
static const VkFormat formats[PRESENT_COUNT]={RADV_DISPLAY_COLOR,VK_FORMAT_UNDEFINED,VK_FORMAT_UNDEFINED,
#ifdef SP_COMPACT_GUARD
    RADV_DISPLAY_COLOR,RADV_DISPLAY_COLOR,
#endif
};
static const uint32_t sizes[PRESENT_COUNT]={0,RADV_PRESENT_STRIDE,sizeof(struct radv_hud),
#ifdef SP_COMPACT_PAIR
    [5]=RADV_PRESENT_STRIDE,
#endif
};
static const struct shader shader={
    "present",of_present,sizeof of_present,bindings,PRESENT_COUNT,{8,8,1},formats,sizes
};

void radv_present_destroy(struct radv_present *p)
{
    if (!p || !p->context) return;
    radv_retire(p->context,&p->pass);
    radv_release(p->context,&p->hud);
    for (unsigned i=0;i<RADV_PRESENT_SLOTS;i++)
        radv_release(p->context,p->buffers+i);
    *p=(struct radv_present){0};
}

static int import_slot(struct radv_context *c, struct radv_resource *dst, void *host,
                       PFN_vkGetMemoryHostPointerPropertiesEXT query)
{
    const VkExternalMemoryHandleTypeFlagBits kind=VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
    VkMemoryHostPointerPropertiesEXT props={.sType=VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
    if (query(c->device,kind,host,&props)) return 0;
    VkExternalMemoryBufferCreateInfo external={
        .sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=kind};
    VkBufferCreateInfo buffer={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=&external,
        .size=RADV_PRESENT_STRIDE,.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};
    VkBuffer handle;
    if (c->CreateBuffer(c->device,&buffer,NULL,&handle)) return 0;
    ++c->live;
    *dst=(struct radv_resource){.buffer=handle,.size=RADV_PRESENT_STRIDE,
        .type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
    VkMemoryRequirements req;
    c->GetBufferMemoryRequirements(c->device,handle,&req);
    uint32_t bits=req.memoryTypeBits & props.memoryTypeBits;
    if (!bits || req.size>RADV_PRESENT_STRIDE || (uintptr_t)host%req.alignment) return 0;
    VkImportMemoryHostPointerInfoEXT pointer={.sType=VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
        .handleType=kind,.pHostPointer=host};
    VkMemoryAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&pointer,
        .allocationSize=RADV_PRESENT_STRIDE};
    while (!(bits & 1u)) { bits>>=1; alloc.memoryTypeIndex++; }
    VkDeviceMemory memory;
    if (c->AllocateMemory(c->device,&alloc,NULL,&memory)) return 0;
    ++c->live;
    /* Imported bytes already belong to VideoOut. Exclude from the local heap. */
    dst->memory=memory;
    return c->BindBufferMemory(c->device,handle,memory,0)==VK_SUCCESS;
}

int radv_present_init(struct radv_present *p, struct radv_context *c,
                      PFN_vkGetDeviceProcAddr get, void *base)
{
    if (!p || !c || !get || !base || (uintptr_t)base%(2u<<20)) return 0;
#define LOAD(name) (PFN_vk##name)get(c->device,"vk" #name)
    PFN_vkGetMemoryHostPointerPropertiesEXT query=LOAD(GetMemoryHostPointerPropertiesEXT);
    *p=(struct radv_present){.context=c,.pipeline=LOAD(CmdBindPipeline),.bind=LOAD(CmdBindDescriptorSets),
        .dispatch=LOAD(CmdDispatch),.barrier=LOAD(CmdPipelineBarrier),.update=LOAD(CmdUpdateBuffer)};
#undef LOAD
    if (!query || !p->pipeline || !p->bind || !p->dispatch || !p->barrier || !p->update) goto fail;
    if (radv_allocate(c,&p->hud,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                      (VkExtent3D){0},sizeof(struct radv_hud))) goto fail;
    for (unsigned i=0;i<RADV_PRESENT_SLOTS;i++)
        if (!import_slot(c,p->buffers+i,(char *)base+i*RADV_PRESENT_STRIDE,query)) goto fail;
    if (radv_compile_sets(c,&shader,&p->pass,RADV_PRESENT_SLOTS,p->sets)) goto fail;
    return 1;
fail:
    radv_present_destroy(p);
    return 0;
}

int radv_present_hud(struct radv_present *p,VkCommandBuffer cmd,const struct radv_hud *hud)
{
    return radv_present_pair_hud(p,cmd,hud,0);
}

int radv_present_pair_hud(struct radv_present *p,VkCommandBuffer cmd,
                          const struct radv_hud *hud,int midpoint)
{
    if (!p || !p->context || !cmd) return 0;
#ifdef SP_COMPACT_STABLE
    /* The reserved word travels with the HUD even for a hidden overlay.
     * This keeps the slot descriptors and scanout allocation unchanged. */
    struct radv_hud snapshot={0};
    if (hud && hud->width) snapshot=*hud;
    snapshot.reserved=!!midpoint;
    p->midpoint=snapshot.reserved;
    hud=&snapshot;
#else
    (void)midpoint;
#endif
    if (hud && hud->width) {
        if (!hud->scale || !hud->pitch || hud->x>=3840 || hud->width>3840-hud->x ||
            hud->y>=2160 || hud->height>2160-hud->y || hud->stripe>hud->width) return 0;
        for (unsigned i=0;i<24;i+=8)
            if (((hud->panel>>i)&255u)>224u) return 0;
        p->update(cmd,p->hud.buffer,0,sizeof *hud,hud);
    } else {
#ifdef SP_COMPACT_STABLE
        p->update(cmd,p->hud.buffer,0,offsetof(struct radv_hud,colors),hud);
#else
        const uint32_t empty[4]={0};
        p->update(cmd,p->hud.buffer,0,sizeof empty,empty);
#endif
    }
    p->hud_set=1;
    return 1;
}

int radv_present_record(struct radv_present *p, VkCommandBuffer cmd,
                        const struct radv_resource *src, unsigned slot)
#ifdef SP_COMPACT_GUARD
{
    if (!p || p->midpoint) return 0;
    return radv_present_record_pair(p,cmd,src,slot,src,src);
}

int radv_present_record_pair(struct radv_present *p, VkCommandBuffer cmd,
                             const struct radv_resource *src,unsigned slot,
                             const struct radv_resource *previous,
                             const struct radv_resource *current)
#endif
{
    if (!p || !p->context || !cmd || !src || slot>=RADV_PRESENT_SLOTS ||
        src->extent.width!=RADV_PRESENT_W || src->extent.height!=RADV_PRESENT_H ||
        src->extent.depth!=1) return 0;
    struct radv_pass pass=p->pass;
    pass.set=p->sets[slot];
#ifdef SP_COMPACT_GUARD
    if (!previous || !current || previous->extent.width!=src->extent.width ||
        previous->extent.height!=src->extent.height || current->extent.width!=src->extent.width ||
        current->extent.height!=src->extent.height) return 0;
#endif
    const struct radv_resource resources[]={*src,p->buffers[slot],p->hud,
#ifdef SP_COMPACT_GUARD
        *previous,*current,
#ifdef SP_COMPACT_PAIR
        p->buffers[p->midpoint ? (slot+1)%RADV_PRESENT_SLOTS : slot],
#endif
#endif
    };
    if (!radv_bind(p->context,&pass,resources,PRESENT_COUNT)) return 0;
    if (!p->hud_set && !radv_present_hud(p,cmd,NULL)) return 0;
    radv_dependency((struct barriers){.legacy=p->barrier},cmd);
    p->pipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass.pipeline);
    p->bind(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass.layout,0,1,&pass.set,0,NULL);
    p->dispatch(cmd,3840/8,2160/8,1);
#ifdef SP_COMPACT_STABLE
    if (p->midpoint) {
        /* Finish the midpoint read before clearing its flag. The next
         * slot's pre-dispatch dependency makes the update visible. */
        const uint32_t zero=0;
        radv_dependency((struct barriers){.legacy=p->barrier},cmd);
        p->update(cmd,p->hud.buffer,offsetof(struct radv_hud,reserved),sizeof zero,&zero);
        p->midpoint=0;
    }
#endif
    VkMemoryBarrier visible={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    p->barrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&visible,0,NULL,0,NULL);
    return 1;
}
