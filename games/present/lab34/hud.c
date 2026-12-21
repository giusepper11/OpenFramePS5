#define VK_NO_PROTOTYPES
#include "hud.h"
#include "fixed_hud.h"

static const VkDescriptorSetLayoutBinding slots[]={
    {0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
    {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}
};
static const uint32_t sizes[]={LAB_W*LAB_H*4,LAB_WORDS*4};
static const struct shader shader={"fixed_hud",fixed_hud,sizeof fixed_hud,slots,2,{8,8,1},NULL,sizes};

int record_hud(x2_provider *p,struct radv_pass *pass,const x2_pair *pair)
{
    if (!pair->fixed_hud) return 1;
    struct radv_context *c=p->context;
    if (!pass->pipeline && radv_compile(c,&shader,pass)!=VK_SUCCESS) return 0;
    const struct radv_resource buffers[]={*pair->fixed_hud->resource,*pair->mid};
    if (!radv_bind(c,pass,buffers,2)) return 0;
#define LOAD(name) PFN_vk##name name=(PFN_vk##name)p->resolve(c->device,"vk" #name); if (!name) return 0
    LOAD(CmdBindPipeline);
    LOAD(CmdBindDescriptorSets);
    LOAD(CmdDispatch);
    LOAD(CmdPipelineBarrier);
#undef LOAD
    /* ngp_record ends with a memory barrier. The owner waits for each
     * submission before this single descriptor set can be rebound. */
    CmdBindPipeline(pair->cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->pipeline);
    CmdBindDescriptorSets(pair->cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pass->layout,0,1,&pass->set,0,NULL);
    CmdDispatch(pair->cmd,LAB_W/8,LAB_H/8,1);
    radv_dependency((struct barriers){.legacy=CmdPipelineBarrier},pair->cmd);
    return 1;
}
