#include "ogm.h"
#include <assert.h>

static unsigned step,publish;
static VKAPI_ATTR void VKAPI_CALL copy_image(VkCommandBuffer cmd,VkImage image,
    VkImageLayout layout,VkBuffer buffer,uint32_t count,const VkBufferImageCopy *r)
{
    assert(cmd && image && buffer && layout==VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    assert(count==1 && !r->bufferOffset && !r->bufferRowLength && !r->bufferImageHeight);
    assert(r->imageExtent.width==1920 && r->imageExtent.height==1080 && step++==0);
}

static VKAPI_ATTR void VKAPI_CALL barrier(VkCommandBuffer cmd,VkPipelineStageFlags src,
    VkPipelineStageFlags dst,VkDependencyFlags flags,uint32_t n,const VkMemoryBarrier *m,
    uint32_t nb,const VkBufferMemoryBarrier *b,uint32_t ni,const VkImageMemoryBarrier *i)
{
    assert(cmd && src==VK_PIPELINE_STAGE_TRANSFER_BIT &&
           dst==(publish?VK_PIPELINE_STAGE_HOST_BIT:VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT));
    assert(!flags && n==1 && !nb && !b && !ni && !i && step++==1);
    assert(m->srcAccessMask==VK_ACCESS_TRANSFER_WRITE_BIT &&
           m->dstAccessMask==(publish?VK_ACCESS_HOST_READ_BIT:VK_ACCESS_SHADER_READ_BIT));
}

static int ok(void *u) { return !u; }
static void reset(void *u) { assert(!u); }
static int record(void *u,void *cmd,const of_interpolation_input *a,
                  const of_interpolation_input *b,const void *mid)
{
    assert(!u && cmd && a->sequence+1==b->sequence && mid && step++==2);
    return 1;
}

int main(void)
{
    VkDevice device=(VkDevice)(uintptr_t)1;
    VkCommandBuffer cmd=(VkCommandBuffer)(uintptr_t)2;
    ogm_adapter adapter={device,copy_image,barrier};
    struct radv_resource r[3]={0};
    for (unsigned i=0;i<3;i++) {
        r[i].type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        r[i].buffer=(VkBuffer)(uintptr_t)(i+1);
        r[i].size=LAB_WORDS*4;
    }
    struct final_surface a={device,r,7,0,1920,1080,7680,VK_FORMAT_B8G8R8A8_SRGB,1};
    struct final_surface b=a;
    b.resource=r+1;
    b.sequence=1;
    ogm_image image={device,(VkImage)(uintptr_t)3,{1920,1080,1},b.format,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_SAMPLE_COUNT_1_BIT,7,1};
    of_generation g={0};
    of_interpolation_backend backend={ok,record,ok,reset,reset};
    assert(of_generation_open(&g,&backend,NULL));
    assert(of_generation_seed(&g,OF_PACING_FIXED,7,0));
    assert(of_generation_source(&g,7,1,3000)==OF_PACING_X2);
#define REJECT(field,value) do { ogm_image bad=image; bad.field=value; \
    assert(!ogm_record(&g,&adapter,cmd,&a,&b,&bad,r+2)); } while (0)
    REJECT(layout,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    REJECT(samples,VK_SAMPLE_COUNT_4_BIT);
    REJECT(device,VK_NULL_HANDLE);
    REJECT(usage,VK_IMAGE_USAGE_SAMPLED_BIT);
    REJECT(extent.width,3840);
    REJECT(format,VK_FORMAT_R8G8B8A8_SRGB);
    REJECT(sequence,2);
    REJECT(session,8);
#undef REJECT
    assert(!ogm_record(&g,&adapter,cmd,&a,&b,&image,r));
    assert(!step && ogm_record(&g,&adapter,cmd,&a,&b,&image,r+2));
    assert(step==3 && !ogm_record(&g,&adapter,cmd,&a,&b,&image,r+2));
    unsigned delay;
    assert(!ogm_presented(&g,7,1,1,7000,0,16683,&delay));
    assert(of_generation_finish(&g,1));
    assert(!ogm_presented(&g,7,1,0,7000,0,16683,&delay));
    assert(!ogm_presented(&g,8,1,1,7000,0,16683,&delay));
    assert(ogm_presented(&g,7,1,1,7000,0,16683,&delay) && delay==7500);
    assert(ogm_presented(&g,7,1,0,7000,0,16683,&delay) && !delay);
    assert(!ogm_presented(&g,7,1,0,7000,0,16683,&delay));
    assert(of_generation_source(&g,7,2,3000)==OF_PACING_X2);
    a.sequence=1;
    image.sequence=b.sequence=2;
    step=0;
    publish=1;
    assert(ogm_publish(&adapter,cmd,&image,&b) && step==2);
    assert(!ogm_imported(&g,VK_NULL_HANDLE,cmd,&a,&b,r+2));
    assert(!ogm_imported(&g,device,cmd,&a,&b,r+1));
    assert(ogm_imported(&g,device,cmd,&a,&b,r+2) && step==3);
    assert(!of_generation_finish(&g,0) && g.stage==OF_GEN_UNSEEDED);
    assert(!ogm_presented(&g,7,2,1,7000,16683,16683,&delay));
    assert(of_generation_close(&g));
    uint32_t hud[]={0xff000001u,0xff000002u,0xfe000003u};
    ogm_motion flow[]={{0,0},{0,-1},{0,0}};
    ogm_mask(hud,NULL,3);
    assert(hud[0] && hud[1] && !hud[2]);
    ogm_mask(hud,flow,3);
    assert(hud[0]==0xff000001u && !hud[1] && !hud[2]);
}
