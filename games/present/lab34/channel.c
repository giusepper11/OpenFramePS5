/* Single-use control page. No pixels, handles or executable data. */
#define VK_NO_PROTOTYPES
#include "stream.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef LAB_HOST
#include <time.h>
static void pause_poll(void) { struct timespec t={0,10000000}; nanosleep(&t,NULL); }
#else
extern int sceKernelUsleep(unsigned);
static void pause_poll(void) { sceKernelUsleep(10000); }
#endif

enum { PAGE_SIZE34=16384, OFFER=0x34325831, REQUEST, DONE, CANCEL };
typedef struct {
    unsigned state,app,factor,flow,pairs,result;
} control34;

static int channel_name(char name[64],int app)
{
    if (!lab34_target(app)) return 0;
#if defined(LAB_RAGE42) && defined(LAB_HOST)
    snprintf(name,64,"/openframe-test42-%d",app);
#elif defined(LAB_RAGE42)
    snprintf(name,64,"/openframe-x2-42-%d",app);
#elif defined(LAB_HOST)
    snprintf(name,64,"/openframe-test34-%d",app);
#else
    snprintf(name,64,"/openframe-x2-34-%d",app);
#endif
    return 1;
}

static int transition(control34 *c,unsigned from,unsigned to)
{
    return __atomic_compare_exchange_n(&c->state,&from,to,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}

static unsigned state(control34 *c)
{
    return __atomic_load_n(&c->state,__ATOMIC_ACQUIRE);
}

int lab34_serve(int app,x2_stream *s,unsigned *pairs)
{
    char name[64];
    if (!s || !pairs || !channel_name(name,app)) return LAB34_PROTOCOL;
    *pairs=0;
    int fd=shm_open(name,O_CREAT|O_EXCL|O_RDWR,0600);
    if (fd<0) return LAB34_TRANSPORT;
    int rc=LAB34_TRANSPORT;
    if (ftruncate(fd,PAGE_SIZE34)) goto end;
    control34 *c=mmap(NULL,PAGE_SIZE34,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if (c==MAP_FAILED) goto end;
    c->app=(unsigned)app;
    c->factor=2;
    c->flow=33;
    __atomic_store_n(&c->state,OFFER,__ATOMIC_RELEASE);
    for (unsigned i=0;i<500 && state(c)==OFFER && lab34_target(app);i++) pause_poll();
    if (transition(c,OFFER,CANCEL)) rc=LAB34_TIMEOUT;
    else if (state(c)!=REQUEST || !lab34_target(app)) rc=LAB34_PROTOCOL;
    else {
        rc=lab34_session(app,&s->owner,s,pairs);
        c->pairs=*pairs;
        c->result=(unsigned)rc;
        __atomic_store_n(&c->state,DONE,__ATOMIC_RELEASE);
    }
    munmap(c,PAGE_SIZE34);
end:
    close(fd);
    shm_unlink(name);
    return rc;
}

static int request_once(int app,unsigned *pairs,int *pending)
{
    *pending=0;
    char name[64];
    if (!pairs || !channel_name(name,app)) return LAB34_PROTOCOL;
    *pairs=0;
    int fd=shm_open(name,O_RDWR,0);
    if (fd<0) return errno==ENOENT?LAB34_ABSENT:LAB34_TRANSPORT;
    struct stat st;
    if (fstat(fd,&st) || (st.st_mode&077)) {
        close(fd);
        return LAB34_PROTOCOL;
    }
    if (st.st_size!=PAGE_SIZE34) {
        *pending=st.st_size==0;
        close(fd);
        return LAB34_PROTOCOL;
    }
    control34 *c=mmap(NULL,PAGE_SIZE34,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    close(fd);
    if (c==MAP_FAILED) return LAB34_TRANSPORT;
    int rc=LAB34_PROTOCOL;
    unsigned current=state(c);
    *pending=current==0;
    if (current==OFFER && c->app==(unsigned)app && c->factor==2 && c->flow==33 &&
        transition(c,OFFER,REQUEST)) {
        rc=LAB34_TIMEOUT;
        for (unsigned i=0;i<1500 && lab34_target(app);i++) {
            if (state(c)==DONE) {
                unsigned result=c->result,n=c->pairs;
                rc=LAB34_PROTOCOL;
                if (n<=LAB34_MAX_PAIRS && ((!result && n) ||
                    result==LAB34_UNDRAINED || result==LAB34_FAILED)) {
                    *pairs=n;
                    rc=(int)result;
                }
                break;
            }
            pause_poll();
        }
    }
    munmap(c,PAGE_SIZE34);
    return rc;
}

int lab34_request(int app,unsigned *pairs)
{
    int pending;
    return request_once(app,pairs,&pending);
}

int lab34_wait(int app,unsigned *pairs,unsigned *attempts)
{
    if (!attempts || !pairs) return LAB34_PROTOCOL;
    *pairs=0;
    for (*attempts=1;;++*attempts) {
        int pending;
        int rc=request_once(app,pairs,&pending);
        /* A publisher may still be sizing or initializing its page.
         * Never retry after claiming a session or seeing a bad offer. */
        if (*attempts>=501 || (!pending && rc!=LAB34_ABSENT)) return rc;
        pause_poll();
    }
}
