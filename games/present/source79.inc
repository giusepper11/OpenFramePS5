/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <openframe/agc_source.h>
#include <stdlib.h>

typedef unsigned long long wide79;
static unsigned held79[2],takes79,drops79,peak79,delay79,errors79;
static uint64_t leased79[2],lease79;
static struct memory arena79[3];
static unsigned used79,high79,requests79,frees79;
static void *reserve79(void *user,uint64_t bytes,int type,void *hint)
{
    (void)user;
    ++requests79;
    for (unsigned i=0;i<3;i++) if (!arena79[i].ptr && alloc(arena79+i,bytes,type,hint)) {
        used79+=arena79[i].bytes;
        if (high79<used79) high79=used79;
        return arena79[i].ptr;
    }
    return NULL;
}

static void free79(void *user,void *p,uint64_t bytes)
{
    (void)user;
    for (unsigned i=0;i<3;i++) if (arena79[i].ptr==p && arena79[i].bytes==bytes &&
        release(arena79+i)) {
        used79-=bytes;
        ++frees79;
        return;
    }
    ++errors79;
}

static of_source_status take79(void *user,const of_completed_color *f)
{
    (void)user;
    unsigned slot=f->surface==endpoint69(1);
    if (delay79) return OF_SOURCE_PENDING;
    if (held79[slot] || ready[slot]+1!=f->timestamp_us || f->surface!=endpoint69(slot))
        return OF_SOURCE_UNAVAILABLE;
    held79[slot]=f->id;
    leased79[slot]=sceKernelGetProcessTime();
    if (++takes79-drops79>peak79) peak79=takes79-drops79;
    return OF_SOURCE_OK;
}

static void drop79(void *user,const of_completed_color *f)
{
    (void)user;
    unsigned slot=f->surface==endpoint69(1);
    if (held79[slot]!=f->id) ++errors79;
    held79[slot]=0;
    lease79=sceKernelGetProcessTime()-leased79[slot];
    ++drops79;
}

static unsigned values79[7][2*LAB_PAIRS];
static int compare79(const void *a,const void *b)
{
    unsigned x=*(const unsigned *)a,y=*(const unsigned *)b;
    return (x>y)-(x<y);
}

static void report79(unsigned phase,unsigned metric,unsigned count)
{
    unsigned *v=values79[metric];
    uint64_t sum=0;
    for (unsigned i=0;i<count;i++) sum+=v[i];
    qsort(v,count,sizeof *v,compare79);
    LOG("79 phase=%u metric=%u n=%u us=%u/%u/%u sum=%llu\n",phase,metric,count,
        v[(count-1)/2],v[(count*95-1)/100],v[count-1],(wide79)sum);
}

/* Constant color patches plus a moving white tile and a producer ID. */
static void mark79(unsigned id)
{
    uint32_t *p=endpoint69(id%2);
    for (unsigned t=0;t<4;t++) {
        uint32_t color=t==0?0xff0000ff:t==1?0xffff0000:t==2+id%2?0xffffffff:0xff000000;
        for (unsigned j=0;j<16384;j++) p[t*16384+j]=color;
    }
    p[4*16384]=0xff000000|id;
    flush(p,4*65536+64);
}

static int colors79(void *base,int swapped)
{
    uint32_t *p=base;
    flush(p,64);
    flush(p+16384,64);
    unsigned red=p[swapped?16384:0],blue=p[swapped?0:16384];
    return (red&255)>200 && ((red>>16)&255)<55 &&
        (blue&255)<55 && ((blue>>16)&255)>200;
}

#define REQUIRE79(expr) do { if (!(expr)) { LOG("79 fail line=%d i=%u\n",__LINE__,i); return 0; } } while (0)
static int window79(display *d,unsigned phase,unsigned n,unsigned view)
{
    unsigned i=0,tag=view*30000,fallback=0,miss=0,resets=0,generated_count=0;
    int agc=phase>=2,x2=phase==3;
    of_frame_source *source=NULL;
    of_source_config sc={OF_SOURCE_VERSION,sizeof sc,view,NULL,take79,drop79};
    of_agc_profile profile={1920,1080,33,OF_AGC_SDR8,OF_AGC_SDR8,
        OF_AGC_BT709,OF_AGC_SRGB,OF_AGC_SRGB,OF_AGC_FULL};
    of_agc_requirements req;
    takes79=drops79=peak79=high79=requests79=frees79=0;
    REQUIRE79(!used79 && !held79[0] && !held79[1]);
    REQUIRE79(!sceVideoOutSetFlipRate(d->video,x2?0:1));
    LOG("79 begin phase=%u view=%u n=%u\n",phase,view,n);
    if (phase==1) REQUIRE79(!of_source_create(&sc,&source));
    if (agc) {
        REQUIRE79(!of_agc_query(&profile,&req) && alloc(&generated,req.output_bytes,3,NULL));
        of_agc_config c={OF_AGC_ABI,req.peak_bytes,NULL,reserve79,free79};
        of_agc_surface slots[3];
        for (unsigned k=0;k<3;k++) slots[k]=(of_agc_surface){
            (uintptr_t)(k==2?generated.ptr:endpoint69(k)),k==2?generated.bytes:STRIDE,
            LAB_W,LAB_H,0,OF_AGC_SDR8};
        REQUIRE79(!of_bridge_open(&sc,&c,slots,79));
    }
    uint64_t shown=0,last_start=0;
    uint64_t previous_hash=0;
    unsigned changes=0;
    for (i=0;i<=n;i++) {
        unsigned slot=i%2,scan=x2?0:slot;
        REQUIRE79(!held79[slot]);
        uint64_t wait=wait_us69;
        REQUIRE79(get76(i));
        uint64_t started=started69;
        mark79(i);
        uint32_t *input=endpoint69(slot);
        REQUIRE79(input[4*16384]==(0xff000000|i));
        of_completed_color f={OF_SOURCE_VERSION,sizeof f,view,i+1+(phase==4 && i>=4?2:0),
            i+1,LAB_W,LAB_H,OF_COLOR_RGBA8,OF_COLOR_SRGB,79,input};
        int made=0;
        if (phase==1) {
            of_color_pair pair;
            REQUIRE79(of_source_offer(source,&f,&pair)==(i?OF_SOURCE_PAIR:OF_SOURCE_WARMUP));
            if (i) REQUIRE79(pair.previous.id==i && pair.current.id==i+1 && !of_source_finish(source,1));
        } else if (agc) {
            int recovery=phase==4;
            if (recovery && i==2) {
                delay79=1;
                REQUIRE79(of_bridge_offer(&f)==OF_SOURCE_PENDING);
                delay79=0;
                REQUIRE79(!of_bridge_reset());
                ++resets;
            } else {
                if (recovery && i==6) { REQUIRE79(!of_bridge_reset()); ++resets; }
                int warm=!i || (recovery && (i==3 || i==4 || i==6 || i==8));
                REQUIRE79(of_bridge_offer(&f)==(warm?OF_SOURCE_WARMUP:OF_SOURCE_PAIR));
                if (recovery && i==4) ++resets;
                if (recovery && i==7) {
                    REQUIRE79(of_bridge_offer(&f)==OF_SOURCE_BUSY && !of_bridge_reset());
                    ++resets;
                } else if (!warm) {
                    int rc=of_bridge_generate();
                    if (rc==OF_AGC_IN_FLIGHT) unsafe_gpu=1;
                    REQUIRE79(!rc);
                    REQUIRE79(of_agc_get_telemetry().sequence==f.id);
                    made=1;
                    ++generated_count;
                    if (phase==2) {
                        REQUIRE79(colors79(generated.ptr,0));
                        uint64_t hash=0;
                        for (unsigned t=2;t<135;t++) {
                            uint32_t *p=(uint32_t *)generated.ptr+t*16384;
                            flush(p,64);
                            hash=hash*31+*p;
                        }
                        if (i>1 && previous_hash!=hash) ++changes;
                        previous_hash=hash;
                    }
                }
            }
        }
        uint64_t done=sceKernelGetProcessTime(),mid=0,real,convert=0;
        if (x2 && i) {
            REQUIRE79(made && show76(d,1,generated.ptr));
            convert=sceKernelGetProcessTime()-done;
            if (i==1) REQUIRE79(colors79((char *)d->base+STRIDE,1));
            REQUIRE79(flip(d,1,++tag,&mid,&fallback) && mid>shown);
        }
        uint64_t begin=sceKernelGetProcessTime();
        REQUIRE79(show76(d,scan,input));
        convert+=sceKernelGetProcessTime()-begin;
        if (!i) REQUIRE79(colors79((char *)d->base+scan*STRIDE,1));
        if (i<n) REQUIRE79(!held79[1-slot] && !launch69(i+1));
        REQUIRE79(flip(d,scan,++tag,&real,&fallback) && real>shown && real>mid && real>=started);
        if (i) {
            unsigned j=i-1;
            values79[0][j]=started-last_start;
            values79[1][x2?2*j:j]=(x2?mid:real)-shown;
            if (x2) values79[1][2*j+1]=real-mid;
            values79[2][j]=wait_us69-wait;
            values79[3][j]=phase?lease79:0;
            values79[4][j]=made?of_agc_get_telemetry().generation_ns/1000:0;
            values79[5][j]=real-started;
            values79[6][j]=convert;
            miss+=x2?((mid-shown>25000)+(real-mid>25000)):(real-shown>50000);
            if (i<=3 || i%900==0 || i==n)
                LOG("79 trace view=%u id=%u start=%llu done=%llu mid=%llu real=%llu\n",
                    view,(unsigned)f.id,(wide79)started,(wide79)done,(wide79)mid,(wide79)real);
        }
        shown=real;
        last_start=started;
    }
    REQUIRE79(flip(d,-1,++tag,NULL,NULL));
    unsigned bypass=agc?of_agc_get_telemetry().bypasses:0;
    if (agc) REQUIRE79(!of_bridge_close() && release(&generated));
    if (source) REQUIRE79(!of_source_destroy(&source));
    for (unsigned m=0;m<7;m++) report79(phase,m,m==1 && x2?2*n:n);
    LOG("79 end view=%u pairs=%u lease=%u/%u peak=%u miss=%u fallback=%u resets=%u bypass=%u changes=%u\n",
        view,generated_count,takes79,drops79,peak79,miss,fallback,resets,bypass,changes);
    LOG("79 ledger view=%u requests=%u frees=%u sdk=%u mid=%u remaining=%u viewer=%llu\n",
        view,requests79,frees79,high79,agc?(unsigned)generated.bytes:0,used79,(wide79)viewer_bytes(1));
    return (phase!=2 || changes==n-1) && !errors79 && !used79 && requests79==frees79 && takes79==drops79 && !fallback && !bypass;
}

int main(void)
{
    display d={.video=-1};
    LOG("79 start 0.4.0 Hangar SDR Flow33\n");
    int ok=!sceAgcInit(PS5_AGC_INIT_VERSION) && open_display(&d,2) &&
        alloc(&command,ALIGN,3,NULL) && alloc(&sources,2*STRIDE,3,NULL) &&
        viewer_open(&dev68) && attach68();
    if (ok) {
        peak68[0]=(unsigned)viewer_bytes(1);
        LOG("79 renderer=%u inputs=%u display=%u commands=%u\n",peak68[0],
            (unsigned)sources.bytes,d.bytes,(unsigned)command.bytes);
        for (unsigned phase=0;ok && phase<=4;phase++) ok=window79(&d,phase,60,phase+1);
        if (ok) {
            ok=close_display(&d);
            d=(display){.video=-1};
            ok=ok && open_display(&d,2) && window79(&d,4,10,6) &&
                window79(&d,0,LAB_PAIRS,7) && window79(&d,3,LAB_PAIRS,8);
        }
    }
    if (ok) {
        close68();
        ok=!unsafe_gpu && close_display(&d) && release(&sources) && release(&command);
    }
    /* On uncertainty leave all mappings intact until process teardown. */
    LOG("79 %s requesting shell exit\n",ok?"COMPLETE":"FAIL");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
