/* Replay only after the timed run. The original negative-height BGRA8 BMPs
 * stay on the console. Stream a few rows at a time without modifying them. */
struct rgb_error {
    /* Even 3 * 3840 * 2160 * 255^2 fits in 41 bits. */
    uint64_t sum,sumsq;
    unsigned peak,gt2,gt8;
};

static void measure_rgb(struct rgb_error *m,uint32_t ref,uint32_t now)
{
    unsigned peak=0;
    for (unsigned shift=0;shift<24;shift+=8) {
        unsigned a=(ref>>shift)&255,b=(now>>shift)&255;
        unsigned d=a>b?a-b:b-a;
        if (d>peak) peak=d;
        m->sum+=d;
        m->sumsq+=d*d;
    }
    if (peak>m->peak) m->peak=peak;
    m->gt2+=peak>2;
    m->gt8+=peak>8;
}

static int compare_reference(const char *path,const uint32_t *pixels,struct rgb_error *m)
{
    FILE *file=fopen(path,"rb");
    if (!file || !pixels) {
        if (file) fclose(file);
        return -1;
    }
    unsigned char magic[2];
    uint32_t fields[13];
    static uint32_t block[SP_OUT_W*16];
    int changed=0;
    if (fread(magic,1,2,file)!=2 || magic[0]!='B' || magic[1]!='M' ||
        fread(fields,1,sizeof fields,file)!=sizeof fields || fields[2]!=54 ||
        fields[4]!=SP_OUT_W || fields[5]!=(uint32_t)-SP_OUT_H || fields[6]!=(1u|(32u<<16)) ||
        fields[7]!=0) {
        fclose(file);
        return -1;
    }
    for (unsigned i=0;i<SP_OUT_W*SP_OUT_H;i+=SP_OUT_W*16) {
        size_t count=SP_OUT_W*SP_OUT_H-i;
        if (count>SP_OUT_W*16) count=SP_OUT_W*16;
        if (fread(block,sizeof *block,count,file)!=count) { fclose(file); return -1; }
        for (size_t k=0;k<count;k++) {
            unsigned pixel=i+(unsigned)k;
#if defined(SP_COMPACT) || defined(SP_HANGAR_VISUAL)
            pixel=sp_tile_index(pixel%SP_OUT_W,pixel/SP_OUT_W);
#endif
            if (block[k]==pixels[pixel]) continue;
            ++changed; /* Exact BGRA comparison includes alpha. */
            measure_rgb(m,block[k],pixels[pixel]);
        }
    }
    return fclose(file)?-1:changed;
}

#ifdef SP_HANGAR_VISUAL
#include "../hangar/visual.inc"
#endif
static int replay_pair(sp_renderer *r,sp_effects *e,float poses[6][8],unsigned index,
                       const uint32_t **out_real,const uint32_t **out_mid)
{
    const char *error=NULL;
    sp_camera camera={.tour=1};
    float previous[16]={0};
    const uint32_t *real=NULL,*mid=NULL;
#ifdef SP_HANGAR
    enum { LAST=180 };
    sp_pose(&camera,poses,0);
#else
    enum { LAST=32 };
#endif
    for (unsigned i=0;i<=LAST;i++) {
        float vp[16],jitter[2];
        sp_inputs inputs;
#ifdef SP_HANGAR
        sp_step(&camera,poses,(sp_input){0,128,128,128,128,0,0},i?1.f/30:0);
        hg_frame(r,camera.eye,index,i,i?i-1:0);
#else
        if (!sp_motion_pose(&camera,poses,811+index,2*i)) return 0;
        sp_objects(r,1,camera.pose,sp_motion_seconds(2*i),sp_motion_seconds(i?2*i-2:0));
#endif
        sp_matrix(&camera,vp);
#ifdef SP_COMPACT
#ifdef SP_COMPACT_STABLE
        sp_compact_jitter(i,jitter);
#else
        jitter[0]=jitter[1]=0;
#endif
        const int upscale=0;
#else
        sp_jitter(i%32,jitter);
        const int upscale=1;
#endif
        if (!sp_draw_gpu(r,vp,i?previous:vp,jitter[0],jitter[1],&inputs,&error) ||
            !sp_effects_run_ex(e,&inputs,upscale,1,!i,0,upscale?2:0,jitter,1.f/30,tanf(camera.fov*.5f),
                               &real,&mid,&error)) {
            LOG("quality replay failed %s\n",error?error:"render");
            return 0;
        }
#ifdef SP_HANGAR_VISUAL
        if (!hg_capture(index,i,mid,real)) return 0;
#endif
        memcpy(previous,vp,sizeof vp);
    }
    *out_real=real;
    *out_mid=mid;
    return real && mid;
}

#ifdef SP_SCRATCH_CONTROL
#include <stdlib.h>
static void compare_pair(unsigned section,unsigned trial,const uint32_t *ref,const uint32_t *now)
{
    unsigned changed=0;
    struct rgb_error m={0};
    for (unsigned i=0;i<SP_OUT_W*SP_OUT_H;i++) {
        if (ref[i]==now[i]) continue;
        changed++;
        measure_rgb(&m,ref[i],now[i]);
    }
    LOG("AB section=%u trial=%u diff=%u rgb_sum=%llu max=%u\n",section,trial,changed,
        (unsigned long long)m.sum,m.peak);
}
#endif

static int compare_replay(sp_renderer *r,sp_effects *e,float poses[6][8],FILE *report)
{
    int exact=0;
#if defined(SP_COMPACT) || defined(SP_HANGAR_VISUAL)
    /* profile_step drained the final flip. Slots +1 and +2 are private
     * until replay finishes and no additional VideoOut flip is queued. */
    sp_output(e,1,(last_slot+1)%4,0,0,NULL);
#else
    sp_output(e,0,0,0,0,NULL);
#endif
    for (unsigned index=0;index<PROFILE_SECTIONS;index++) {
        const uint32_t *real,*mid;
#ifdef SP_SCRATCH_CONTROL
        /* Compare two independent controls with two shared-output runs.
         * Allocate the CPU reference only after closing the measured trace. */
        size_t bytes=SP_OUT_W*SP_OUT_H*sizeof(uint32_t);
        uint32_t *ref=malloc(bytes);
        if (!ref) return -1;
        for (unsigned trial=0;trial<4;trial++) {
            sp_separate_output(e,trial<2);
            if (!replay_pair(r,e,poses,index,&real,&mid)) { free(ref); return -1; }
            if (!trial) memcpy(ref,mid,bytes);
            else compare_pair(index+1,trial,ref,mid);
        }
        free(ref);
#else
        if (!replay_pair(r,e,poses,index,&real,&mid)) return -1;
#endif
        int delta[2];
        for (unsigned k=0;k<2;k++) {
            char path[96];
#ifdef SP_HANGAR
            snprintf(path,sizeof path,"/data/OpenFrame-Hangar-001-%u-%s.bmp",index,k?"mid":"real");
#else
            snprintf(path,sizeof path,"/data/OpenFrame-Sponza-%u-%s.bmp",811+index,k?"mid":"next");
#endif
            struct rgb_error m={0};
            const char *kind=k?"mid":"real";
            delta[k]=compare_reference(path,k?mid:real,&m);
            if (delta[k]<0) {
                LOG("quality section=%u kind=%s diff=-1\n",index+1,kind);
                if (report) return -1;
            } else {
                char row[176];
                int n=snprintf(row,sizeof row,
                    "quality section=%u kind=%s diff=%d rgb_sum=%llu rgb_sumsq=%llu max=%u gt2=%u gt8=%u\n",
                    index+1,kind,delta[k],(unsigned long long)m.sum,(unsigned long long)m.sumsq,
                    m.peak,m.gt2,m.gt8);
                if (n<=0 || (size_t)n>=sizeof row) return -1;
                if (report && fwrite(row,1,(size_t)n,report)!=(size_t)n) return -1;
                LOG("%s",row);
            }
            exact+=delta[k]==0;
        }
        LOG("quality section=%u real_diff=%d mid_diff=%d\n",index+1,delta[0],delta[1]);
    }
    return exact;
}

static int verify_pairs(sp_renderer *r,sp_effects *e,float poses[6][8])
{
#ifdef SP_HANGAR_VISUAL
    if (!hg_open()) return -1;
    int result=compare_replay(r,e,poses,NULL);
    return fclose(hg_file)?-1:result;
#elif defined(SP_COMPACT)
#ifdef SP_HANGAR
    const char *path="/data/OpenFrame-Hangar-quality" PROFILE_SET ".tsv";
#else
    const char *path="/data/OpenFrame-Sponza-quality" PROFILE_SET ".tsv";
#endif
    FILE *prior=fopen(path,"rb");
    if (prior) { fclose(prior); return -1; }
    if (errno!=ENOENT) return -1;
    FILE *report=fopen(path,"wb");
    if (!report) return -1;
    int result=compare_replay(r,e,poses,report);
    return fclose(report)?-1:result;
#else
    return compare_replay(r,e,poses,NULL);
#endif
}
