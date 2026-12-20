#ifndef OPENFRAME_RADV_COMPACT_H
#define OPENFRAME_RADV_COMPACT_H
#include "generation.h"
#include "compact_spv.h"

struct compact_filter {
    struct radv_pass pass;
    struct radv_resource depth,params;
};

static int compact_create(struct compact_filter *s,struct generation *g)
{
#define IMAGE(i) {i,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}
    static const VkDescriptorSetLayoutBinding layout[]={
        IMAGE(0),IMAGE(1),IMAGE(2),IMAGE(3),IMAGE(4),IMAGE(5),IMAGE(6),
        {7,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
#undef IMAGE
    static const VkFormat formats[]={VK_FORMAT_R32G32B32A32_SFLOAT,VK_FORMAT_R32G32_SFLOAT,
        VK_FORMAT_R32_SFLOAT,RADV_DISPLAY_COLOR,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R32_SFLOAT,
        RADV_DISPLAY_COLOR,VK_FORMAT_UNDEFINED};
    static const uint32_t bytes[8]={[7]=16};
    static const struct shader shader={"compact.resolve",compact_spv,sizeof compact_spv,
        layout,8,{8,8,1},formats,bytes};
    struct radv_context *c=g->flow.c;
    int own_depth=1;
#ifdef OF_FG_EMBEDDED
    own_depth=!c->borrow_inputs;
#endif
    if (radv_compile(c,&shader,&s->pass)) return 0;
    if (own_depth && radv_allocate(c,&s->depth,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,VK_FORMAT_R32_SFLOAT,
                                  (VkExtent3D){g->render.width,g->render.height,1},0)) return 0;
    return !radv_allocate(c,&s->params,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,VK_FORMAT_UNDEFINED,
                       (VkExtent3D){0},16);
}

static void compact_destroy(struct compact_filter *s,struct radv_context *c)
{
    radv_retire(c,&s->pass);
    radv_release(c,&s->depth);
    radv_release(c,&s->params);
}

static int compact_record(struct compact_filter *s,struct generation *g,VkCommandBuffer cmd,
                          VkImageView raw,VkImageView reactive,const struct temporal_frame *frame)
{
    struct flow *f=&g->flow;
    struct radv_resource inputs[]={
        {.view=raw,.format=VK_FORMAT_R32G32B32A32_SFLOAT,.type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE},
        g->slots[FG_MOTION],g->slots[FG_DEPTH],g->slots[FG_PREVIOUS],s->depth,
        {.view=reactive,.format=VK_FORMAT_R32_SFLOAT,.type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE},
        f->resources[OF_COLOR],s->params};
    if (!radv_bind(f->c,&s->pass,inputs,8)) return 0;
    float constants[]={frame->jitter[0],frame->jitter[1],frame->reset?1.f:0.f,0};
    f->update(cmd,s->params.buffer,0,sizeof constants,constants);
    if (frame->reset && s->depth.image)
        radv_transition(f->barriers,cmd,s->depth.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_ACCESS_SHADER_READ_BIT);
    radv_dependency(f->barriers,cmd);
    f->pipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,s->pass.pipeline);
    f->bind(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,s->pass.layout,0,1,&s->pass.set,0,NULL);
    f->dispatch(cmd,(g->render.width+7)/8,(g->render.height+7)/8,1);
    radv_dependency(f->barriers,cmd);
    return 1;
}
#endif
