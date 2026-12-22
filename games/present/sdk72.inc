/* The application owns the input targets, the output, and the direct memory pool. */
static struct memory pool72[3];
static unsigned live72;
static void *allocate72(void *user,uint64_t bytes,int type,void *hint)
{
    struct memory *pool=user;
    for (unsigned i=0;i<3;i++) if (!pool[i].ptr) {
        if (!alloc(pool+i,bytes,type,hint)) return NULL;
        ++live72;
        return pool[i].ptr;
    }
    return NULL;
}

static void release72(void *user,void *ptr,uint64_t bytes)
{
    struct memory *pool=user;
    for (unsigned i=0;i<3;i++) if (pool[i].ptr==ptr && pool[i].bytes==bytes) {
        if (release(pool+i)) --live72;
        return;
    }
}

static int setup72(void)
{
    of_agc_config config={OF_AGC_ABI,1,pool72,allocate72,release72};
    if (of_agc_initialize(&config)!=OF_AGC_INVALID || live72) return 0;
    config.budget=BUDGET-1;
    if (of_agc_initialize(&config) || of_agc_shutdown() || live72 ||
        of_agc_initialize(&config) || live72!=3) return 0;
    for (unsigned i=0;i<3;i++) {
        const struct ng_image *im=i==2?outputs+1:inputs+i;
        of_agc_surface s={im->address,im->bytes,3840,2160,0,OF_AGC_RX_PQ10};
        if (i<2) {
#ifdef LAB_TILED71
            s.layout=OF_AGC_RX_FP16;
#else
            s.layout=OF_AGC_LINEAR_FP16;
            s.pitch_bytes=30720;
#endif
        }
        if (!i) {
            of_agc_surface fallback=s;
            fallback.width=1920;
            fallback.height=1080;
            fallback.layout=OF_AGC_SDR8;
            if (of_agc_register_surface(i,&fallback)!=OF_AGC_BYPASS) return 0;
        }
        if (of_agc_register_surface(i,&s)) return 0;
    }
    return 1;
}

int toggle72(void)
{
    return !of_agc_enable(0) && of_agc_submit_frame(0,0,1)==OF_AGC_BYPASS &&
           !of_agc_enable(1) && of_agc_submit_frame(0,0,0)==OF_AGC_BYPASS && live72==3;
}

static int generate72(unsigned id)
{
    int rc;
    if (!id) {
        if ((rc=of_agc_submit_frame(id%2,id,1))) return rc;
    }
    if ((rc=of_agc_submit_frame((id+1)%2,id+1,1))) return rc;
    return of_agc_generate_frame(real_confirmed);
}
