/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "init59.h"
#include "../gpu.h"
#include "../bridge.h"
#include "fixture55.h"
#include "timing.h"
#include <ps5platform/kernel.h>

#include <inttypes.h>
#include <stdio.h>
#include <ps5platform/agc.h>
#include <ps5platform/klog.h>

int32_t lab_init59_run(void)
{
    char message[96];
    const uint32_t version = PS5_AGC_INIT_VERSION;

    snprintf(message, sizeof message, "[PresentLab] init59 begin version=0x%08" PRIx32 "\n", version);
    sceKernelDebugOutText(0, message);
    int32_t result = sceAgcInit(version);
    snprintf(message, sizeof message, "[PresentLab] init59 result=0x%08" PRIx32 " vulkan=skipped\n",
             (uint32_t)result);
    sceKernelDebugOutText(0, message);
    if (result) return result;

    /* Two linear inputs and three tiled scratch outputs, never registered
     * with VideoOut. On failure the process retains all outstanding mappings. */
    enum { bytes=5*BR_STRIDE, alignment=2*1024*1024 };
    void *base=NULL;
    int64_t phys=-1;
    if (sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),bytes,alignment,3,&phys) ||
        sceKernelMapDirectMemory(&base,bytes,0x33,0,phys,alignment) ||
        gpu_open() || gpu_import_history(base,BR_STRIDE) ||
        gpu_attach((char *)base+2*BR_STRIDE,BR_STRIDE,3)) return __LINE__;
    uint32_t *next=(uint32_t *)((char *)base+BR_STRIDE);
    for (unsigned y=0;y<LAB_H;y++)
        for (unsigned x=0;x<LAB_W;x++)
            next[y*LAB_W+x]=fixture55_pixel(x+2,y,LAB_W,LAB_H);
    __asm__ volatile("mfence" ::: "memory");
    for (unsigned i=0;i<BR_BYTES/4;i+=16)
        __asm__ volatile("clflushopt %0" : "+m"(next[i]));
    __asm__ volatile("mfence" ::: "memory");
    lab_frame mid={.slot=2,.a=0,.b=1,.kind=MID};
    if (gpu_render(&mid)) return __LINE__;
    const uint32_t *summary=gpu_summary();
    snprintf(message,sizeof message,"[PresentLab] init59 synthetic mid=%08x flags=%u alpha=%u ticks=%llu\n",
        summary[0],summary[1],summary[2],(unsigned long long)agc_time.gpu_ticks);
    sceKernelDebugOutText(0,message);
    if (!agc_time.gpu_ticks || summary[1]!=7 || summary[2]) return __LINE__;
    gpu_detach();
    gpu_close();
    if (sceKernelMunmap(base,bytes) || sceKernelReleaseDirectMemory(phys,bytes)) return __LINE__;
    return 0;
}
