/* Synthetic handles. Do not require a Vulkan device or driver. */
#include "layers.h"
#include "present.h"
#include "../../src/radv/memory_profile.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    struct sp_memory memory;
    struct radv_context context;
    struct temporal temporal;
    struct generation generation;
    struct radv_layers layers;
    struct radv_present scanout;
    struct radv_resource rcas_config,encoded,staging;
} sp_effects;

#define profile_write(...) ((void)token,fprintf(__VA_ARGS__))
typedef sp_effects of_compact;
#include "../../src/radv/memory.inc"

int main(void)
{
    sp_effects e={0};
    struct radv_resource *t=e.temporal.slots;
    t[PYRAMID]=(struct radv_resource){.memory=(VkDeviceMemory)1,.allocation_bytes=1024,
                                     .view=(VkImageView)6};
    t[MIP0].view=(VkImageView)2;
    t[MIP1].view=(VkImageView)3;
    t[COLOR]=(struct radv_resource){.memory=(VkDeviceMemory)4,.allocation_bytes=512};
    e.scanout.buffers[0].memory=(VkDeviceMemory)5;
    e.context.allocated=1536;
    e.context.peak=2048;
    sp_memory_reset(&e);
    sp_memory_begin(&e,1);
    if (e.context.observe_bind) return 1;
    sp_memory_begin(&e,0);
    const struct radv_resource a[]={t[MIP0],t[MIP1],t[COLOR],t[COLOR],e.scanout.buffers[0]};
    e.context.observe_bind(&e,"example",a,5);
    e.context.observe_bind(&e,"example",t+PYRAMID,1);
    sp_memory_pass(&e,"example",1);
    sp_memory_pass(&e,"example",0);
    FILE *file=tmpfile();
    if (!file || !sp_memory_dump(&e,file)) return 2;
    rewind(file);
    char text[1024]={0};
    if (!fread(text,1,sizeof text-1,file) || fclose(file)) return 3;
    if (!strstr(text,"mem_total\t1536\t2048\t33554432\n") ||
        !strstr(text,"mem_pass\texample\t1\t1536\t1024\tfsr.COLOR,fsr.PYRAMID\n") ||
        !strstr(text,"mem_pass\texample\t0\t1024\t1024\tfsr.PYRAMID\n")) return 4;
    sp_memory_reset(&e);
    e.context.allocated++;
    sp_memory_begin(&e,0);
    if (!e.memory.failed) return 5;
    puts("Synthetic Vulkan allocation accounting passed");
    return 0;
}
