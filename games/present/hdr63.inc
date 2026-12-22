#ifdef LAB_CAPTURE65
/* Save only the completed final pair, outside the timed intervals. */
static int capture65(const display *d)
{
#ifdef LAB_RUNTIME67
    const unsigned build=67;
#elif defined(LAB_COMPACT65)
    const unsigned build=65;
#elif defined(LAB_HDR64)
    const unsigned build=64;
#else
    const unsigned build=63;
#endif
    char path[96];
    snprintf(path,sizeof path,"/data/openframe/pq%u-%llu.bin",build,
             (unsigned long long)sceKernelGetProcessTime());
    FILE *file=fopen(path,"wbx");
    if (!file) { LOG("capture open failed errno=%d\n",errno); return 0; }
    for (unsigned i=0;i<d->bytes;i+=64)
        __asm__ volatile("clflushopt %0" : "+m"(((char *)d->base)[i]) : : "memory");
    __asm__ volatile("mfence" ::: "memory");
    int ok=1;
    for (unsigned i=0;i<2 && ok;i++)
        ok=fwrite((char *)d->base+i*STRIDE,4,VIDEO46_WORDS,file)==VIDEO46_WORDS;
    if (fclose(file)) ok=0;
    LOG("capture=%s bytes=%u ok=%d\n",path,8*VIDEO46_WORDS,ok);
    return ok;
}
#endif

#ifdef LAB_COMPARE72
#include "compare72.inc"
#endif

// Two alternating scanout slots. A confirmed flip retires the other slot.
static int present63(display *d)
{
#ifdef LAB_CAPTURE65
    /* The final macro-tile row contains sixteen unrendered lines. */
    memset(d->base,0,d->bytes);
    for (unsigned i=0;i<d->bytes;i+=64)
        __asm__ volatile("clflushopt %0" : "+m"(((char *)d->base)[i]) : : "memory");
    __asm__ volatile("mfence" ::: "memory");
#endif
    int rc=gpu_open();
    if (!rc) rc=gpu_attach(d->base,STRIDE,2);
    if (rc) { LOG("setup error=%d\n",rc); return 0; }
    uint64_t bytes[4];
    gpu_memory63(bytes);
#ifdef LAB_HDR64
    LOG("bytes graph=%llu history=%llu auxiliary=%llu video=%u agc_peak=%llu tracked_peak=%llu\n",
#else
    LOG("bytes graph=%llu history=%llu auxiliary=%llu video=%u vk_peak=%llu tracked_peak=%llu\n",
#endif
        (unsigned long long)bytes[0],(unsigned long long)bytes[1],(unsigned long long)bytes[2],
        d->bytes,(unsigned long long)bytes[3],(unsigned long long)(bytes[3]+d->bytes));
#if defined(LAB_STRESS65) || defined(LAB_SCENE68)
    /* Keep the same source sequence and vary only serialized producer work.
     * Each source fence retires before another pass uses the same endpoint. */
#ifdef LAB_SCENE68
    const unsigned repetitions[]={1};
#ifdef LAB_SDK72
    uint64_t soak_start=sceKernelGetProcessTime();
    unsigned windows=0;
    do {
#endif
#else
    const unsigned repetitions[]={1,4,8};
#endif
    for (unsigned phase=0;phase<sizeof repetitions/sizeof repetitions[0];phase++) {
        uint64_t producer=0,copy=0;
        LOG("stress phase=%u source_passes=%u\n",phase,repetitions[phase]);
#endif
    uint64_t start=0,last=0,total=0,worst=0;
    unsigned late=0,fallback=0,distinct=0;
    uint64_t times[LAB_PAIRS];
    rc=gpu_source(ORBIT,0);
    for (unsigned i=0;i<LAB_PAIRS && !rc;i++) {
        for (unsigned mid=0;mid<2;mid++) {
            lab_frame frame={6301+2*i+mid,mid,i,i+mid,mid?MID:REAL};
#if defined(LAB_STRESS65) || defined(LAB_SCENE68)
            frame.tag+=phase*2*LAB_PAIRS;
#ifdef LAB_SDK72
            frame.tag+=windows*2*LAB_PAIRS;
#endif
            if (mid) {
                uint64_t source_start=sceKernelGetProcessTime();
                for (unsigned j=0;j<repetitions[phase] && !rc;j++) rc=gpu_source(ORBIT,i+1);
                if (rc) break;
                producer+=sceKernelGetProcessTime()-source_start;
            }
#else
            if (mid && (rc=gpu_source(ORBIT,i+1))) break;
#endif
            uint64_t before=sceKernelGetProcessTime();
            rc=gpu_render(&frame);
            if (rc) break;
            uint64_t elapsed=sceKernelGetProcessTime()-before;
#if defined(LAB_STRESS65) || defined(LAB_SCENE68)
            if (!mid) copy+=elapsed;
#endif
            const uint32_t *stats=gpu_summary();
            if (stats[2] || (!mid && stats[1])) {
                LOG("bad PQ pair=%u mid=%u flags=%x bad=%x\n",i,mid,stats[1],stats[2]);
                return 0;
            }
            if (mid) {
                unsigned j=i;
                while (j && times[j-1]>elapsed) { times[j]=times[j-1]; --j; }
                times[j]=elapsed;
                total+=elapsed;
                if (elapsed>worst) worst=elapsed;
                distinct+=(stats[1]&6)==6;
            }
#ifdef LAB_ASYNC69
#ifdef LAB_COMPARE72
            sample72(d,mid,samples72[i][mid]);
#endif
            if (!mid && (rc=launch69(i+1))) break;
#endif
            uint64_t now;
            if (!flip(d,mid,frame.tag,&now,&fallback)) return 0;
#ifdef LAB_RUNTIME67
            confirmed67(mid);
#endif
            if (!i || i+1==LAB_PAIRS) {
                LOG("pair=%u mid=%u signature=%x us=%llu\n",i,mid,stats[0],(unsigned long long)elapsed);
                if (output_range(d->video,mid?"mid":"real")!=2) return 0;
            }
            if (!last) start=now;
            else if (now<=last) return 0;
            else if (now-last>25025) ++late;
            last=now;
        }
    }
    if (rc) { LOG("GPU error=%d\n",rc); return rc<0?-1:0; }
    LOG("pairs=%u duration_us=%llu intervals=%u late=%u fallback=%u distinct=%u mid_mean_us=%llu mid_max_us=%llu\n",
        LAB_PAIRS,(unsigned long long)(last-start),2*LAB_PAIRS-1,late,fallback,distinct,
        (unsigned long long)(total/LAB_PAIRS),(unsigned long long)worst);
    LOG("mid_p95_us=%llu\n",(unsigned long long)times[(LAB_PAIRS*95+99)/100-1]);
#ifdef LAB_CAPTURE65
    if (!capture65(d)) return 0;
#endif
#if defined(LAB_STRESS65) || defined(LAB_SCENE68)
#ifdef LAB_ASYNC69
    LOG("residual_mean_us=%llu real_mean_us=%llu exposed_pair_us=%llu\n",
#else
    LOG("source_mean_us=%llu real_mean_us=%llu pair_work_mean_us=%llu\n",
#endif
        (unsigned long long)(producer/LAB_PAIRS),(unsigned long long)(copy/LAB_PAIRS),
        (unsigned long long)((total+copy+producer)/LAB_PAIRS));
    if (distinct!=LAB_PAIRS) return 0;
    }
#ifdef LAB_SDK72
    ++windows;
    uint64_t current[4];
    gpu_memory63(current);
    if (memcmp(bytes,current,sizeof current) || !toggle72()) return 0;
    LOG("window=%u elapsed_ms=%llu bytes=%llu toggle=1 bypass=1\n",windows,
        (unsigned long long)((sceKernelGetProcessTime()-soak_start)/1000),(unsigned long long)current[3]);
    } while (sceKernelGetProcessTime()-soak_start<UINT64_C(1000000)*LAB_SOAK72);
#ifdef LAB_COMPARE72
    return replay72(d);
#endif
#endif
    return 1;
#else
    return distinct!=0;
#endif
}

#ifdef LAB_SDK72
/* Exercise the application's SDR fallback with a neutral calibration frame.
 * The SDK never processes this image. Blank before changing registrations. */
static int transition72(display *d)
{
    for (unsigned hdr=0;hdr<2;hdr++) {
        if (!flip(d,-1,BLANK-hdr-1,NULL,NULL) ||
            !checked("unregister",sceVideoOutUnregisterBuffers(d->video,0))) return 0;
        d->registered=0;
        uint64_t attr[10]={0};
        struct ps5_video_out_buffer buffers[2]={0};
        buffers[0].data=d->base;
        buffers[1].data=(char *)d->base+STRIDE;
        sceVideoOutSetBufferAttribute2(attr,hdr?VIDEO46_PQ:PS5_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8_SDR,
            PS5_VIDEO_OUT_TILING_64KB_R_X,hdr?3840:1920,hdr?2160:1080,0,0,0);
        d->registered=checked("register",sceVideoOutRegisterBuffers2(d->video,0,0,buffers,2,attr,0,NULL));
        if (!d->registered) return 0;
        if (!hdr) {
            uint32_t *pixels=d->base;
            for (unsigned i=0;i<LAB_WORDS;i++) pixels[i]=0xff404040u;
            for (unsigned i=0;i<LAB_WORDS;i+=16)
                __asm__ volatile("clflushopt %0" : "+m"(pixels[i]) : : "memory");
            __asm__ volatile("mfence" ::: "memory");
            if (!flip(d,0,720,NULL,NULL)) return 0;
            output_range(d->video,"sdr1080");
        }
    }
    LOG("fallback_sdr1080=confirmed restored_pq2160=registered\n");
    return output_range(d->video,"restored")==2;
}
#endif

int main(void)
{
    display d={.video=-1};
#ifdef LAB_SDK72
#ifdef SP_HANGAR
    LOG("build=72 scene=HangarRT AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 direct=1 async=1\n");
#else
    LOG("build=72 scene=Sponza AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 direct=1 async=1\n");
#endif
#elif defined(LAB_ASYNC69)
#ifdef SP_HANGAR
    LOG("build=69 scene=HangarRT AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 direct=1 async=1\n");
#else
    LOG("build=69 scene=Sponza AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 direct=1 async=1\n");
#endif
#elif defined(LAB_SCENE68)
#ifdef SP_HANGAR
    LOG("build=68 scene=HangarRT AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 synthetic_scene=0\n");
#else
    LOG("build=68 scene=Sponza AGC LSFG4 Flow33 X2 3840x2160 FP16 PQ BT2020 synthetic_scene=0\n");
#endif
#elif defined(LAB_RUNTIME67)
    LOG("build=67 AGC LSFG4 Flow33 X2 3840x2160 PQ BT2020 synthetic_scene=1\n");
#elif defined(LAB_COMPACT65)
    LOG("build=65 AGC LSFG4 Flow33 X2 3840x2160 PQ BT2020 synthetic_scene=1\n");
#elif defined(LAB_HDR64)
    LOG("build=64 AGC LSFG4 Flow33 X2 3840x2160 PQ BT2020 synthetic_scene=1\n");
#else
    LOG("build=63 Vulkan LSFG4 Flow33 X2 3840x2160 PQ BT2020 synthetic_scene=1\n");
#endif
    int ok=0;
    if (open_display(&d,2) && output_range(d.video,"registered")==2) {
#ifdef LAB_SDK72
        if (!transition72(&d)) goto finish72;
#endif
        ok=present63(&d);
        if (ok>=0) {
            gpu_detach();
            gpu_close();
        }
    }
#ifdef LAB_SDK72
finish72:
#endif
    if (ok<0 || !close_display(&d)) ok=0;
    else if (ok) LOG("blank=confirmed released=1\n");
    LOG("%s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
