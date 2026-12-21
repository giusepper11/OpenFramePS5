/* No driver calls. Handles are opaque tokens for descriptor checks. */
#include <openframe/generation_vulkan.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Failed: %s\n",#x); return 1; } } while (0)
static int ok(void *p) { return p!=NULL; }
static void clear(void *p) { (void)p; }
static int record(void *p,void *cmd,const of_interpolation_input *a,
                  const of_interpolation_input *b,const void *dst)
{
    ++*(int *)p;
    return cmd && a->resource && b->resource && dst;
}

int main(void)
{
    of_generation s={0};
    of_interpolation_backend ops={ok,record,ok,clear,clear};
    int calls=0;
    VkDevice device=(VkDevice)(uintptr_t)1;
    VkCommandBuffer cmd=(VkCommandBuffer)(uintptr_t)2;
    of_vk_generation v={device,64,64,16384};
    of_vk_source a={device,(VkBuffer)(uintptr_t)3,16384,VK_FORMAT_B8G8R8A8_SRGB,64,64,256,1,0,1};
    of_vk_source b=a;
    of_vk_target dst={device,(VkBuffer)(uintptr_t)5,16384};
    b.buffer=(VkBuffer)(uintptr_t)4;
    b.sequence=1;
    CHECK(of_generation_open(&s,&ops,&calls));
    CHECK(of_generation_seed(&s,OF_PACING_FIXED,1,0));
    CHECK(of_generation_source(&s,1,1,15000)==OF_PACING_X2);
#define RECORD() of_vk_generation_record(&s,&v,cmd,&a,&b,&dst)
    b.ready=0; CHECK(!RECORD()); b.ready=1;
    b.pitch=255; CHECK(!RECORD()); b.pitch=256;
    b.session=2; CHECK(!RECORD()); b.session=1;
    b.sequence=2; CHECK(!RECORD()); b.sequence=1;
    b.device=(VkDevice)(uintptr_t)7; CHECK(!RECORD()); b.device=device;
    b.format=VK_FORMAT_UNDEFINED; CHECK(!RECORD()); b.format=a.format;
    b.bytes=16383; CHECK(!RECORD()); b.bytes=16384;
    dst.bytes=16383; CHECK(!RECORD()); dst.bytes=16384;
    dst.buffer=a.buffer; CHECK(!RECORD()); dst.buffer=(VkBuffer)(uintptr_t)5;
    CHECK(!calls && RECORD() && calls==1 && !RECORD());
    CHECK(of_generation_finish(&s,1));
    CHECK(of_generation_midpoint(&s,1,7000,0,16683)==7500 && of_generation_real(&s,1));
    CHECK(of_generation_close(&s));
    return 0;
}
