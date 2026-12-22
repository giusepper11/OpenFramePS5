/* SPDX-License-Identifier: GPL-3.0-or-later
 * Standalone Flow 33. PQ words remain packed except inside the FP16 graph. */
#include "programs64.inc"
static struct memory history64;

static int close_graph(void)
{
    return !unsafe_gpu && release(&history64) && release(&video) && release(&work) && release(&fixed);
}

int gpu_open(void)
{
    return sceAgcInit(PS5_AGC_INIT_VERSION)?__LINE__:0;
}

int gpu_attach(void *base,unsigned stride,unsigned count)
{
    if (!base || count!=2 || stride!=32*1024*1024 ||
        !native_open(&recorder,pack33,sizeof pack33,3840,2160,65536)) return __LINE__;
    struct ng_graph *g=&recorder.graph;
    if (g->fixed_bytes>16*1024*1024 || g->images_bytes>256*1024*1024) return __LINE__;
    size_t code_at=(g->fixed_bytes+255u)&~(size_t)255u;
    void *hint=(void *)(uintptr_t)(((uint64_t)g->address32_hi<<32)+0x10000000u);
    if (!alloc(&fixed,code_at+8*CODE_SLOT,12,hint) ||
        !ng_graph_reach(g,(uintptr_t)fixed.ptr) || !alloc(&work,g->images_bytes,12,NULL) ||
        !alloc(&command,2*(CMD_WORDS+16)*sizeof(uint32_t),12,NULL)) return __LINE__;
#ifndef LAB_COMPACT65
    if (!alloc(&history64,2*stride,3,NULL)) return __LINE__;
#endif
    programs=(unsigned char *)fixed.ptr+code_at;
    if (load_programs64()) return __LINE__;
    struct ng_image frame;
    if (ng_image_linear(&frame,NG_FMT_RGBA16F,3840,2160) || frame.pitch!=3840 ||
        frame.bytes<3840*2160*8) return __LINE__;
#ifdef LAB_COMPACT65
    const unsigned frames=2;
#else
    const unsigned frames=3;
#endif
    if (!alloc(&video,frames*round_up(frame.bytes),3,NULL)) return __LINE__;
    for (unsigned i=0;i<frames;i++) {
        images[i]=frame;
        images[i].address=(uintptr_t)video.ptr+i*round_up(frame.bytes);
    }
    for (unsigned i=0;i<2;i++) {
#ifdef LAB_COMPACT65
        inputs[i]=images[i];
#else
        inputs[i]=(struct ng_image){.address=(uintptr_t)history64.ptr+i*stride,.bytes=3840*2160*4};
#endif
        outputs[i]=(struct ng_image){.address=(uintptr_t)base+i*stride,.bytes=stride};
    }
#ifdef LAB_COMPACT65
    /* The real flip retires slot 1 before either write-only list runs. */
    if (ng_image_tiled(images+2,NG_FMT_RGBA8,3840,2160) || images[2].bytes>stride ||
        (outputs[1].address&65535)) return __LINE__;
    images[2].address=outputs[1].address;
#endif
    return 0;
}

void gpu_memory63(uint64_t bytes[4])
{
    bytes[0]=fixed.bytes+work.bytes+video.bytes;
    bytes[1]=history64.bytes;
    bytes[2]=command.bytes;
    bytes[3]=bytes[0]+bytes[1]+bytes[2];
}
const uint32_t *gpu_summary(void) { return summary; }
