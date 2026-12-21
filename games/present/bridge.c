/* Two trusted local processes. No remote addresses or variable buffer sizes. */
#include "bridge.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#ifdef LAB_HOST
#include "gpu.h"
#define FILE_NAME "surface4.pages"
#else
#define FILE_NAME "/data/openframe/surface4-pages"
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
enum { PORT=39174, MAGIC=0x34465242, TOTAL=2*BR_STRIDE };
static int peer=-1,mode;
static void *pages;
static unsigned next_id;
static uint32_t *slot(unsigned id)
{
    return (uint32_t *)((char *)pages+(id%2)*BR_STRIDE);
}
unsigned bridge_signature(const uint32_t *pixels)
{
    unsigned value=2166136261u;
    for (unsigned y=90;y<LAB_H;y+=180) for (unsigned x=120;x<LAB_W;x+=240)
        value=(value^pixels[y*LAB_W+x])*16777619u;
    return value;
}
static int io(void *data,size_t bytes,int writing)
{
    char *p=data;
    while (bytes) {
        ssize_t n=writing?send(peer,p,bytes,MSG_NOSIGNAL):recv(peer,p,bytes,0);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) return 0;
        bytes-=n;
        p+=n;
    }
    return 1;
}
static int channel(void)
{
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if (fd<0) return 0;
    struct sockaddr_in addr={0};
#ifndef LAB_HOST
    addr.sin_len=sizeof addr;
#endif
    addr.sin_family=AF_INET;
    addr.sin_port=htons(PORT);
    addr.sin_addr.s_addr=htonl(0x7f000001u);
#ifdef BR_PRODUCER
    int reuse=1;
    setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
    struct pollfd wait={fd,POLLIN,0};
    if (!bind(fd,(struct sockaddr *)&addr,sizeof addr) && !listen(fd,1) &&
        poll(&wait,1,60000)>0) peer=accept(fd,NULL,NULL);
    close(fd);
    if (peer<0) return 0;
#else
    if (connect(fd,(struct sockaddr *)&addr,sizeof addr)) { close(fd); return 0; }
    peer=fd;
#endif
    int one=1;
#ifdef SO_NOSIGPIPE
    if (setsockopt(peer,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one)) return 0;
#endif
    struct timeval timeout={10,0};
    return !setsockopt(peer,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one) &&
        !setsockopt(peer,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout) &&
        !setsockopt(peer,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
}
void bridge_close(void)
{
    if (pages) munmap(pages,TOTAL);
    if (peer>=0) close(peer);
    pages=NULL; peer=-1; mode=LOCAL; next_id=0;
}
void *bridge_pages(void) { return pages; }
int bridge_mode(void) { return mode; }
#ifdef BR_PRODUCER
static int serve(void)
{
    if (!channel()) return 0;
    uint32_t hello[3]={0};
    if (!io(hello,sizeof hello,0) || hello[0]!=MAGIC || !hello[2] || hello[2]>BR_COUNT) return 0;
    mode=hello[1];
#if defined(LAB_HOST) && !defined(BR_CPU)
    if (mode!=IMPORTED || gpu_open() || gpu_import_history(pages,BR_STRIDE)) return 0;
#else
    if (mode!=SHARED_COPY && mode!=STREAM_COPY) return 0;
#endif
    for (;;) {
        uint32_t request[2];
        if (!io(request,sizeof request,0) || request[0]!=MAGIC || request[1]!=next_id) return 0;
        if (next_id==hello[2]) return io(request,sizeof request,1);
        uint32_t *p=slot(next_id);
#if defined(LAB_HOST) && !defined(BR_CPU)
        int rc=gpu_source(0,next_id);
        if (rc<0) _exit(3);
        if (rc || !gpu_history(next_id)) return 0;
#else
        unsigned n=next_id+1;
        for (unsigned i=0;i<LAB_W*LAB_H;i++)
            p[i]=0xff000000u|((i+n*13u)&255)|(((i/LAB_W+n*3)&255)<<8)|
                 (((i%LAB_W/8+n*7)&255)<<16);
#endif
        uint32_t header[]={MAGIC,next_id,BR_BYTES,bridge_signature(p)};
        __atomic_store_n(p+BR_BYTES/4,next_id+1,__ATOMIC_RELEASE);
        if (!io(header,sizeof header,1) || (mode==STREAM_COPY && !io(p,BR_BYTES,1))) return 0;
        ++next_id;
    }
}
int main(void)
{
    int fd=open(FILE_NAME,O_CREAT|O_EXCL|O_RDWR,0600);
    if (fd<0) return 2;
    if (!ftruncate(fd,TOTAL)) pages=mmap(NULL,TOTAL,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    close(fd);
    if (pages==MAP_FAILED) pages=NULL;
    int ok=pages && serve();
#ifdef LAB_HOST
#ifndef BR_CPU
    gpu_close();
#endif
    FILE *out=stdout;
#else
    FILE *out=fopen("/data/openframe/surface4-producer.txt","wx");
#endif
    if (out) {
        fprintf(out,"surface=4 role=producer mode=%d frames=%u released=%d\n",mode,next_id,ok);
        fclose(out);
    }
    bridge_close();
    return unlink(FILE_NAME) || !ok;
}
#else
#ifdef LAB_HOST
enum { COUNT=3 };
#else
enum { COUNT=BR_COUNT };
#endif
int bridge_connect(void)
{
    if (!channel()) { bridge_close(); return 0; }
#if defined(LAB_HOST) && !defined(BR_CPU)
    int flags=O_RDWR,prot=PROT_READ|PROT_WRITE;
#else
    int flags=O_RDONLY,prot=PROT_READ;
#endif
    int fd=open(FILE_NAME,flags|O_NOFOLLOW);
    if (fd>=0) {
        struct stat st;
        if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==TOTAL)
            pages=mmap(NULL,TOTAL,prot,MAP_SHARED,fd,0);
        close(fd);
        if (pages==MAP_FAILED) pages=NULL;
    }
#if defined(LAB_HOST) && !defined(BR_CPU)
    if (!pages) return -1;
    mode=IMPORTED;
#else
    mode=pages?SHARED_COPY:STREAM_COPY;
#endif
    uint32_t hello[]={MAGIC,mode,COUNT};
    return io(hello,sizeof hello,1)?mode:-1;
}
int bridge_receive(unsigned id,void *target)
{
    uint32_t request[]={MAGIC,id},header[4];
    if (id!=next_id || id>=COUNT || !io(request,sizeof request,1) || !io(header,sizeof header,0) ||
        header[0]!=MAGIC || header[1]!=id || header[2]!=BR_BYTES) return 0;
    if (mode==STREAM_COPY) {
        if (!io(target,BR_BYTES,0)) return 0;
    } else {
        uint32_t *p=slot(id);
        if (__atomic_load_n(p+BR_BYTES/4,__ATOMIC_ACQUIRE)!=id+1) return 0;
        if (mode==SHARED_COPY) memcpy(target,p,BR_BYTES);
        else if (target!=p) return 0;
    }
    if (bridge_signature(target)!=header[3]) return 0;
    ++next_id;
    return 1;
}
int bridge_finish(void)
{
    uint32_t end[]={MAGIC,COUNT};
    return next_id==COUNT && io(end,sizeof end,1) && io(end,sizeof end,0) &&
        end[0]==MAGIC && end[1]==COUNT;
}
#endif
