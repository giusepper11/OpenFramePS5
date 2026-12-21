/* Standalone synthetic compute check. No viewer or presentation required. */
#include "gpu.h"
#include "bridge.h"
#include <stdio.h>
#include <sys/mman.h>
#include <ps5platform/kernel.h>

int main(void)
{
    FILE *out=fopen("/data/openframe/surface7-preflight.txt","wx");
    if (!out) return 2;
    fprintf(out,"surface=7 stage=open direct_bytes=%lld\n",(long long)sceKernelGetDirectMemorySize());
    fflush(out);
    int rc=gpu_open();
    struct gpu_probe info;
    gpu_probe_info(&info);
    fprintf(out,"stage=device rc=%d clock_vk=%d pipeline_vk=%d heaps=%u types=%u visible=%u\n",
            rc,info.clock,info.pipeline,info.heaps,info.types,info.visible);
    fflush(out);
    void *base=MAP_FAILED;
    if (!rc) {
        base=mmap(NULL,2*BR_STRIDE,PROT_READ|PROT_WRITE,MAP_ANON|MAP_SHARED,-1,0);
        if (base==MAP_FAILED) rc=1;
    }
    if (!rc) rc=gpu_import_history(base,BR_STRIDE);
    if (base!=MAP_FAILED) fprintf(out,"stage=import rc=%d\n",rc);
    fflush(out);
    for (unsigned i=0;!rc && i<3;i++) {
        rc=gpu_source(ORBIT,i);
        uint32_t *p=(uint32_t *)((char *)base+(i%2)*BR_STRIDE);
        if (!rc && (!gpu_history(i) || p[0]!=(0xff290000u|i) ||
                    p[LAB_W*LAB_H-1]!=p[0] || !(p[LAB_W*LAB_H/2]>>24))) rc=1;
        fprintf(out,"frame=%u rc=%d\n",i,rc);
        fflush(out);
    }
    if (rc>=0) {
        gpu_close();
        if (base!=MAP_FAILED) munmap(base,2*BR_STRIDE);
    }
    fprintf(out,"complete=%d\n",!rc);
    return fclose(out) || rc!=0;
}
