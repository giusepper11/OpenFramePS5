/* Cooperative shared pages. Only fixed requests travel over loopback. */
#include "bridge.h"
#if defined(LAB_GPU7) && defined(BR_PRODUCER)
#include "gpu.h"
#endif
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#ifdef LAB_HOST
#include <time.h>
#define BACKING "surface5b-pages"
#define NAME "/openframe-surface5b-test"
#ifndef BR_PRODUCER
static uint64_t clock_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
}
static void delay(unsigned us)
{
    struct timespec t={0,us*1000};
    nanosleep(&t,NULL);
}
#endif
#else
#define BACKING "/data/openframe/surface5b-pages"
#define NAME "/openframe-surface5b"
extern uint64_t sceKernelGetProcessTime(void);
extern int sceKernelUsleep(unsigned);
#define clock_us sceKernelGetProcessTime
#define delay sceKernelUsleep
#endif
#define LOAD(x) __atomic_load_n(&(x),__ATOMIC_ACQUIRE)
#define STORE(x,v) __atomic_store_n(&(x),(v),__ATOMIC_RELEASE)
#ifdef LAB_GPU7
#undef NAME
#undef BACKING
#ifdef LAB_HOST
#define NAME "/openframe-surface7-test"
#define BACKING "surface7-pages"
#else
#define NAME "/openframe-surface7"
#define BACKING "/data/openframe/surface7-pages"
#endif
enum { MAGIC=0x37465242, PORT=39177, SURFACE=7 };
#else
enum { MAGIC=0x35465242, PORT=39175, SURFACE=5 };
#endif
enum { PAGE_BYTES=16384, LENGTH=PAGE_BYTES+2*BR_STRIDE };
typedef struct {
    uint32_t magic, ready, signature, receipt;
} control;
static int channel=-1;
static int open_channel(void)
{
    channel=socket(AF_INET,SOCK_DGRAM,0);
    if (channel<0) return 0;
    struct sockaddr_in addr={0};
#ifndef LAB_HOST
    addr.sin_len=sizeof addr;
#endif
    addr.sin_port=htons(PORT);
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(0x7f000001u);
#ifdef BR_PRODUCER
    return bind(channel,(struct sockaddr *)&addr,sizeof addr)==0;
#else
    return connect(channel,(struct sockaddr *)&addr,sizeof addr)==0;
#endif
}
static control *objects[2],*active;
static unsigned next_id;
static int route,stage[2],errors[2];
#ifdef BR_PRODUCER
static int owned[2];
#endif

static void attach(unsigned i)
{
    int flags=O_RDONLY,prot=PROT_READ;
#ifdef BR_PRODUCER
    flags=O_RDWR|O_CREAT|O_EXCL;
    prot|=PROT_WRITE;
#endif
    stage[i]=1;
    int fd=i?open(BACKING,flags|O_NOFOLLOW,0644):shm_open(NAME,flags,0644);
    if (fd<0) { errors[i]=errno; return; }
#ifdef BR_PRODUCER
    owned[i]=1;
    stage[i]=2;
    if (ftruncate(fd,LENGTH)) goto failed;
#else
    struct stat st;
    stage[i]=3;
    if (fstat(fd,&st)) goto failed;
    stage[i]=4;
    if (st.st_size!=LENGTH || (i && !S_ISREG(st.st_mode))) { errno=EINVAL; goto failed; }
#endif
    stage[i]=5;
    control *p=mmap(NULL,LENGTH,prot,MAP_SHARED,fd,0);
    if (p==MAP_FAILED) goto failed;
#ifdef BR_PRODUCER
    memset(p,0,sizeof *p);
    STORE(p->magic,MAGIC);
#else
    stage[i]=6;
    if (LOAD(p->magic)!=MAGIC || LOAD(p->ready) || LOAD(p->receipt)) {
        munmap(p,LENGTH);
        errno=EINVAL;
        goto failed;
    }
#endif
    objects[i]=p;
    stage[i]=0;
    close(fd);
    return;
failed:
    errors[i]=errno;
    close(fd);
}
static uint32_t *pixels(unsigned id)
{
    return (uint32_t *)((char *)active+PAGE_BYTES+(id%2)*BR_STRIDE);
}
unsigned bridge_signature(const uint32_t *p)
{
    unsigned v=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        v=(v^p[y*LAB_W+x])*16777619u;
    return v;
}
void bridge_close(void)
{
    if (channel>=0) close(channel);
    for (unsigned i=0;i<2;i++) {
        if (objects[i]) munmap(objects[i],LENGTH);
        objects[i]=NULL;
#ifdef BR_PRODUCER
        if (owned[i]) {
            if (i) unlink(BACKING);
            else shm_unlink(NAME);
        }
#endif
    }
    active=NULL;
}
#ifdef BR_PRODUCER
static int serve(void)
{
    if (!open_channel()) return 0;
    struct pollfd wait={channel,POLLIN,0};
    for (unsigned n=1;n<=BR_COUNT+1;n++) {
        uint32_t msg[4];
        int timeout=n==1?45000:n>BR_COUNT?10000:3000;
#if defined(LAB_GPU7) && defined(LAB_HOST)
        timeout=120000;
#endif
        if (poll(&wait,1,timeout)<=0 ||
            recv(channel,msg,sizeof msg,0)!=12 || msg[0]!=MAGIC || msg[1]<5 ||
            msg[1]>6 || msg[2]!=n) return 0;
        if (n==1) {
            route=(int)msg[1];
            active=objects[route-5];
#ifdef LAB_GPU7
            if (!active || gpu_import_history(pixels(0),BR_STRIDE)) return 0;
#endif
        }
        if (!active || msg[1]!=(unsigned)route) return 0;
        if (n>BR_COUNT) break;
        uint32_t *p=pixels(n-1);
#ifdef LAB_GPU7
        int rc=gpu_source(ORBIT,n-1);
        if (rc<0) _exit(3); /* An unresolved fence still owns the mapping. */
        if (rc || !gpu_history(n-1) || p[0]!=(0xff290000u|(n-1))) return 0;
#else
        for (unsigned i=0;i<LAB_W*LAB_H;i++)
            p[i]=0xff000000u|((i+n*13u)&255)|(((i/LAB_W+n*3)&255)<<8)|
                 (((i%LAB_W/8+n*7)&255)<<16);
#endif
        active->signature=bridge_signature(p);
        STORE(active->ready,n);
        next_id=n;
    }
    STORE(active->receipt,BR_COUNT);
    return 1;
}
int main(void)
{
#ifdef LAB_GPU7
    if (gpu_open()) return 2;
#endif
    attach(0);
    attach(1);
    int ok=(objects[0] || objects[1]) && serve();
#ifdef LAB_GPU7
    gpu_close();
#endif
    bridge_close();
#ifdef LAB_HOST
    FILE *out=stdout;
#else
#ifdef LAB_GPU7
    FILE *out=fopen("/data/openframe/surface7-producer.txt","wx");
#else
    FILE *out=fopen("/data/openframe/surface5b-producer.txt","wx");
#endif
#endif
    if (!out) return 2;
    fprintf(out,"surface=%d route=%d frames=%u released=%d shm=%d/%d file=%d/%d\n",
            SURFACE,route,next_id,ok,stage[0],errors[0],stage[1],errors[1]);
    return fclose(out) || !ok;
}
#else
#if !defined(LAB_HOST) && !defined(BR_CHECK)
extern int sceKernelDebugOutText(int,const char *);
#endif
int bridge_connect(void)
{
    for (unsigned i=0;i<2;i++) {
#ifdef BR_FILE_ONLY
        if (!i) continue;
#endif
        attach(i);
        if (objects[i]) { active=objects[i]; route=5+i; break; }
    }
#if !defined(LAB_HOST) && !defined(BR_CHECK)
    char msg[160];
    snprintf(msg,sizeof msg,"[PresentLab] surface=%d shm=%d/%d file=%d/%d route=%d\n",
             SURFACE,stage[0],errors[0],stage[1],errors[1],route);
    sceKernelDebugOutText(0,msg);
#endif
    if (active && !open_channel()) return -1;
    return route;
}
int bridge_mode(void) { return route; }
void *bridge_pages(void) { return active?pixels(0):NULL; }

static int request(unsigned n)
{
    uint32_t msg[]={MAGIC,(unsigned)route,n};
    return send(channel,msg,sizeof msg,0)==(ssize_t)sizeof msg;
}

static int wait_value(uint32_t *word,unsigned value)
{
    uint64_t limit=clock_us()+1500000;
    while (LOAD(*word)!=value) {
        if (clock_us()>=limit) return 0;
        delay(80);
    }
    return 1;
}
int bridge_receive(unsigned id,void *target)
{
    if (!active || !target || id!=next_id || id>=BR_COUNT) return 0;
    /* Request N also releases N-2. The presenter has retired its last read. */
    if (!request(id+1)) return 0;
    if (!wait_value(&active->ready,id+1)) return 0;
#ifdef LAB_GPU7
    const uint32_t *p=pixels(id);
    uint32_t marker=0xff290000u|id;
    if (p[0]!=marker || p[LAB_W/2]!=marker || p[LAB_W*LAB_H-1]!=marker) return 0;
#endif
    if (target!=pixels(id)) memcpy(target,pixels(id),BR_BYTES);
    if (LOAD(active->ready)!=id+1 || bridge_signature(target)!=active->signature) return 0;
    ++next_id;
    return 1;
}
int bridge_finish(void)
{
    if (!active || next_id!=BR_COUNT) return 0;
    if (!request(BR_COUNT+1)) return 0;
    return wait_value(&active->receipt,BR_COUNT);
}
#endif
