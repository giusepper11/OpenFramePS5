/* Host replay only. The controller and the Vulkan owner are separate processes. */
#include "rage.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern int test_app;
extern unsigned test_pairs;
int test_next(void *,x2_frame *);
void test_retire(void *,uint64_t,uint64_t);
const uint32_t *test_pixels(unsigned);

enum { BYTES42=LAB_W*LAB_H*4 };
static x2_provider owner;
static struct radv_resource images[2],packed[2];
static VkBuffer upload[2];
static unsigned frames;
static int stale;

static void record_upload(VkCommandBuffer cmd,unsigned k)
{
    VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.image=images[k].image,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,0,NULL,0,NULL,1,&b);
    VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                              .imageExtent=images[k].extent};
    vkCmdCopyBufferToImage(cmd,upload[k],b.image,b.newLayout,1,&region);
    b.oldLayout=b.newLayout;
    b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,0,NULL,0,NULL,1,&b);
}

static int next(void *user,rage42_frame *out)
{
    x2_frame f={0};
    if (!test_next(user,&f)) return 0;
    unsigned k=frames%2;
    upload[k]=f.color.resource->buffer;
    if (frames==1) record_upload(f.cmd,0);
    if (frames) record_upload(f.cmd,k);
    out->image=(ogm_image){f.color.device,images[k].image,images[k].extent,
        images[k].format,VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_SAMPLE_COUNT_1_BIT,f.color.session,f.color.sequence};
    out->packed=packed+k;
    out->cmd=f.cmd;
    out->mid=f.mid;
    out->fixed_hud=f.fixed_hud;
    /* Keep the fourth image and command valid. Only its sequence is stale. */
    if (stale && frames==3) out->image.sequence--;
    frames++;
    return 1;
}

static int submit(void *user,const x2_pair *p)
{
    VkMemoryBarrier visible={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(p->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                         0,1,&visible,0,NULL,0,NULL);
    assert(owner.submit_and_wait(user,p)==1);
    VkDevice d=owner.context->device;
    for (unsigned k=0;k<2;k++) {
        void *mapped=NULL;
        VkMappedMemoryRange r={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
            .memory=packed[k].memory,.size=VK_WHOLE_SIZE};
        assert(!vkMapMemory(d,r.memory,0,VK_WHOLE_SIZE,0,&mapped));
        assert(!vkInvalidateMappedMemoryRanges(d,1,&r));
        assert(!memcmp(mapped,test_pixels(k),BYTES42));
        vkUnmapMemory(d,r.memory);
    }
    return 1;
}

static void release(void *user)
{
    for (unsigned k=0;k<2;k++) {
        radv_release(owner.context,images+k);
        radv_release(owner.context,packed+k);
    }
    owner.close(user);
}

int main(int argc,char **argv)
{
    stale=argc==2 && !strcmp(argv[1],"stale");
    if (stale) test_pairs=3;
    int expected=stale?LAB34_FAILED:0;
    test_app=(int)getpid();
#ifdef LAB_SHARED43
    extern int test43_start(int,unsigned);
    pid_t producer=test43_start(test_app,test_pairs+1);
#endif
    unsigned pairs=99,attempts;
    rage42_source source={0};
    assert(rage42_serve(test_app,&source,&pairs)==LAB34_PROTOCOL && !pairs);
    pid_t child=fork();
    assert(child>=0);
    if (!child) {
        assert(lab34_connect(test_app,&owner)==1);
        for (unsigned k=0;k<2;k++) {
            assert(!radv_allocate(owner.context,images+k,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                VK_FORMAT_B8G8R8A8_SRGB,(VkExtent3D){LAB_W,LAB_H,1},0));
            assert(!radv_allocate(owner.context,packed+k,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                VK_FORMAT_UNDEFINED,(VkExtent3D){0},BYTES42));
        }
        source=(rage42_source){owner,next,test_retire};
        source.owner.submit_and_wait=submit;
        source.owner.close=release;
        assert(rage42_serve(test_app,&source,&pairs)==expected && pairs==2 && frames==test_pairs+1);
        return 0;
    }
    int rc=lab34_wait(test_app,&pairs,&attempts),status;
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
#ifdef LAB_SHARED43
    assert(waitpid(producer,&status,0)==producer && WIFEXITED(status) && !WEXITSTATUS(status));
#endif
    assert(rc==expected && pairs==2);
    assert(lab34_request(test_app,&pairs)==LAB34_ABSENT);
    printf("host Lab 42: two pairs, exact endpoints, simulated flips, stale=%d result=%d\n",stale,rc);
    return 0;
}
