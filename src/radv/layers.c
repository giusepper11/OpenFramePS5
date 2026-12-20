#include "layers.h"
#include "layers_spv.h"
#include "layers_map_spv.h"

#define SLOT(i,type) {i,VK_DESCRIPTOR_TYPE_##type,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}
static const VkDescriptorSetLayoutBinding layout[]={
    SLOT(0,STORAGE_IMAGE), SLOT(1,STORAGE_IMAGE), SLOT(2,STORAGE_IMAGE),
    SLOT(3,STORAGE_IMAGE), SLOT(4,STORAGE_IMAGE), SLOT(5,UNIFORM_BUFFER),
    SLOT(6,STORAGE_IMAGE), SLOT(7,STORAGE_IMAGE), SLOT(8,STORAGE_IMAGE),
    SLOT(9,STORAGE_IMAGE), SLOT(10,SAMPLED_IMAGE), SLOT(11,SAMPLER), SLOT(12,STORAGE_IMAGE)
};
#undef SLOT
static const VkFormat formats[]={
    VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT,
    VK_FORMAT_R32_UINT, VK_FORMAT_R32_UINT, VK_FORMAT_UNDEFINED,
    VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32_SFLOAT,
    VK_FORMAT_R32_UINT, VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_UNDEFINED,
    RADV_DISPLAY_COLOR
};
static const uint32_t bytes[13]={[5]=192};
static const struct shader map_shader={
    "layers_map.comp",layers_map_spv,sizeof layers_map_spv,layout,6,{8,8,1},formats,bytes
};
static const struct shader resolve_shader={
    "layers.comp",layers_spv,sizeof layers_spv,layout,13,{8,8,1},formats,bytes
};

void radv_layers_destroy(struct radv_layers *l, struct generation *g)
{
    struct radv_context *c=g->flow.c;
    if (!c) return;
    radv_retire(c,&l->map);
    radv_retire(c,&l->pass);
    radv_release(c,&l->old_depth);
    radv_release(c,&l->near_map);
    radv_release(c,&l->far_map);
}

int radv_layers_create(struct radv_layers *l, struct generation *g)
{
    VkExtent3D size={g->render.width,g->render.height,1};
    struct radv_context *c=g->flow.c;
#ifdef SP_COMPACT
    const unsigned scale=1;
#else
    const unsigned scale=2;
#endif
    if (!c || g->combined || !size.width || !size.height ||
        size.width>4096 || size.height>4096 ||
        g->display.width!=scale*size.width || g->display.height!=scale*size.height) return 0;
    *l=(struct radv_layers){0};
    if (radv_compile(c,&map_shader,&l->map) || radv_compile(c,&resolve_shader,&l->pass) ||
#ifndef OF_FG_EMBEDDED
        radv_allocate(c,&l->old_depth,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,VK_FORMAT_R32_SFLOAT,size,0) ||
#endif
        radv_allocate(c,&l->near_map,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,VK_FORMAT_R32_UINT,size,0) ||
        radv_allocate(c,&l->far_map,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,VK_FORMAT_R32_UINT,size,0)) {
        radv_layers_destroy(l,g);
        return 0;
    }
    return 1;
}

static struct radv_resource borrowed(VkImageView view, unsigned index)
{
    return (struct radv_resource){.view=view,.format=formats[index],.type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
}

int radv_layers_record(struct radv_layers *l, struct generation *g, VkCommandBuffer cmd,
                       VkImageView background, VkImageView layer, VkImageView front)
{
    if (!g->pending_id || g->reset || !background || !layer || !front) return 0;
    struct flow *f=&g->flow;
    struct radv_resource bindings[]={g->slots[FG_MOTION],borrowed(background,1),borrowed(layer,2),
        l->near_map,l->far_map,g->slots[FG_CB],borrowed(front,6),l->old_depth,g->slots[FG_DEPTH],
        g->slots[FG_MID_DEPTH],f->resources[OF_COLOR],g->slots[FG_LINEAR],g->slots[FG_RESULT]};
    bindings[10].type=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    bindings[10].sampled_layout=VK_IMAGE_LAYOUT_GENERAL;
    if (!radv_bind(f->c,&l->map,bindings,6) || !radv_bind(f->c,&l->pass,bindings,13)) return 0;
    VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    VkClearColorValue zero={0};
    for (unsigned i=3;i<=4;i++) {
        radv_transition(f->barriers,cmd,bindings[i].image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
        f->clear(cmd,bindings[i].image,VK_IMAGE_LAYOUT_GENERAL,&zero,1,&range);
    }
    const struct radv_pass *passes[]={&l->map,&l->pass};
    radv_profile_end(f->c,cmd,"layers.prepare",0);
    for (unsigned i=0;i<2;i++) {
        const struct radv_pass *p=passes[i];
        radv_dependency(f->barriers,cmd);
        f->pipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->pipeline);
        f->bind(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->layout,0,1,&p->set,0,NULL);
        f->dispatch(cmd,(g->render.width+7)/8,(g->render.height+7)/8,1);
        radv_profile_end(f->c,cmd,p->shader->name,0);
    }
    radv_dependency(f->barriers,cmd);
    return 1;
}
