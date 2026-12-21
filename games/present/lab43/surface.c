#include "surface.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

enum { HEADER=16384, LENGTH=HEADER+((OF43_BYTES+HEADER-1)/HEADER)*HEADER,
       MAGIC=0x4f463431, FREE43=1, WRITING, READY, READING };
typedef struct {
    uint32_t magic,state,app,synthetic,width,height,bytes,format;
    uint64_t session,sequence;
} header;
enum { BGRA_SRGB=1 };

static int change(header *h,unsigned from,unsigned to)
{
    return __atomic_compare_exchange_n(&h->state,&from,to,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}

static int attach(of43_stream *s,int app,uint64_t session,int synthetic)
{
    if (!s || s->page || app<=0 || (synthetic!=0 && synthetic!=1)) return OF43_INVALID;
    *s=(of43_stream){.writer=session!=0};
    snprintf(s->name,sizeof s->name,"/of43-%s-%d",synthetic?"test":"bgra",app);
    int fd=shm_open(s->name,session?O_CREAT|O_EXCL|O_RDWR:O_RDWR,0600);
    if (fd<0) return !session && errno==ENOENT?OF43_WAIT:OF43_IO;
    int rc=OF43_IO;
    if (session && ftruncate(fd,LENGTH)) goto failed;
    struct stat st;
    if (fstat(fd,&st)) goto failed;
    if (st.st_size!=LENGTH || (st.st_mode&077)) {
        rc=st.st_size?OF43_INVALID:OF43_WAIT;
        goto failed;
    }
    header *h=mmap(NULL,LENGTH,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if (h==MAP_FAILED) goto failed;
    if (session) {
        h->app=(unsigned)app;
        h->synthetic=(unsigned)synthetic;
        h->width=OF43_WIDTH;
        h->height=OF43_HEIGHT;
        h->bytes=OF43_BYTES;
        h->format=BGRA_SRGB;
        h->session=session;
        h->state=FREE43;
        __atomic_store_n(&h->magic,MAGIC,__ATOMIC_RELEASE);
    } else {
        unsigned magic=__atomic_load_n(&h->magic,__ATOMIC_ACQUIRE);
        if (magic!=MAGIC || h->app!=(unsigned)app || h->synthetic!=(unsigned)synthetic ||
            h->width!=OF43_WIDTH || h->height!=OF43_HEIGHT || h->bytes!=OF43_BYTES ||
            h->format!=BGRA_SRGB || !h->session) {
            rc=magic?OF43_INVALID:OF43_WAIT;
            munmap(h,LENGTH);
            goto failed;
        }
    }
    close(fd);
    s->page=h;
    s->session=h->session;
    return OF43_OK;
failed:
    close(fd);
    if (session) shm_unlink(s->name);
    return rc;
}

int of43_create(of43_stream *s,int app,uint64_t session,int synthetic)
{
    return session?attach(s,app,session,synthetic):OF43_INVALID;
}

int of43_open(of43_stream *s,int app,int synthetic)
{
    return attach(s,app,0,synthetic);
}

int of43_begin(of43_stream *s,uint64_t sequence,uint32_t **pixels)
{
    if (!s || !s->page || !s->writer || s->leased || !pixels ||
        sequence!=s->sequence || sequence==UINT64_MAX) return OF43_INVALID;
    header *h=s->page;
    if (!change(h,FREE43,WRITING)) return OF43_WAIT;
    s->leased=1;
    h->sequence=sequence;
    *pixels=(uint32_t *)((char *)h+HEADER);
    return OF43_OK;
}

int of43_take(of43_stream *s,const uint32_t **pixels)
{
    if (!s || !s->page || s->writer || s->leased || !pixels) return OF43_INVALID;
    header *h=s->page;
    if (!change(h,READY,READING)) return OF43_WAIT;
    if (h->session!=s->session || h->sequence!=s->sequence || h->sequence==UINT64_MAX) {
        change(h,READING,READY);
        return OF43_INVALID;
    }
    s->leased=1;
    *pixels=(const uint32_t *)((char *)h+HEADER);
    return OF43_OK;
}

static int finish(of43_stream *s,unsigned writer)
{
    if (!s || !s->page || s->writer!=writer || !s->leased ||
        !change(s->page,writer?WRITING:READING,writer?READY:FREE43)) return OF43_INVALID;
    s->leased=0;
    s->sequence++;
    return OF43_OK;
}

int of43_commit(of43_stream *s) { return finish(s,1); }
int of43_retire(of43_stream *s) { return finish(s,0); }
int of43_idle(const of43_stream *s)
{
    const header *h=s?s->page:NULL;
    return h && __atomic_load_n(&h->state,__ATOMIC_ACQUIRE)==FREE43;
}

int of43_close(of43_stream *s)
{
    if (!s || !s->page) return OF43_INVALID;
    int rc=OF43_OK;
    if (s->writer && shm_unlink(s->name)) rc=OF43_IO;
    if (munmap(s->page,LENGTH)) rc=OF43_IO;
    *s=(of43_stream){0};
    return rc;
}
