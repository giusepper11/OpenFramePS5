#include "producer.h"
#include "gpu.h"

#ifdef LAB_HOST
#include <time.h>
static uint64_t now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
}
static void pause_us(unsigned us)
{
    struct timespec t={.tv_nsec=us*1000};
    nanosleep(&t,NULL);
}
#else
extern uint64_t sceKernelGetProcessTime(void);
extern int sceKernelUsleep(unsigned);
#define now_us sceKernelGetProcessTime
#define pause_us sceKernelUsleep
#endif

#define READ(x) __atomic_load_n(&(x),__ATOMIC_ACQUIRE)
#define WRITE(x,v) __atomic_store_n(&(x),(v),__ATOMIC_RELEASE)

/* Ready holds id+1 from publication through the final GPU read.
 * A blocked slot never changes the origin of the absolute source clock. */
static void *produce(void *arg)
{
    producer *p=arg;
    uint64_t start=now_us();
    for (unsigned id=0;id<=LAB_PAIRS;id++) {
        uint64_t due=start+lab_deadline(id),now;
#ifdef LAB_SHARED5
        if (p->gated && id) {
            while (!(due=READ(p->due[id]))) {
                if (READ(p->stop)) return NULL;
                pause_us(80);
            }
        }
#endif
        while ((now=now_us())<due) {
            if (READ(p->stop)) return NULL;
            pause_us(due-now>1000?1000:(unsigned)(due-now));
        }
        unsigned index=id%2;
        if (READ(p->ready[index])) ++p->blocked;
        while (READ(p->ready[index])) {
            if (READ(p->stop)) return NULL;
            pause_us(100);
        }
        if (READ(p->stop)) return NULL;
        uint64_t begin=now_us();
        int rc=gpu_source(p->scene,id);
        if (rc) { WRITE(p->error,rc); return NULL; }
#ifdef LAB_PORTABLE17
        /* Controlled publication delay, independent of the source renderer. */
        if ((p->load_period==300 && id%300>=61 && id%300<=180) ||
            (p->load_period==4 && id && !(id%4))) {
            uint64_t elapsed=now_us()-begin;
            if (elapsed<26000) pause_us(26000-(unsigned)elapsed);
        }
#endif
        p->produced[id]=now_us();
        p->render[id]=(uint32_t)(p->produced[id]-begin);
        p->late+=p->produced[id]>due+5000;
        WRITE(p->ready[index],id+1);
    }
    return NULL;
}

int producer_start(producer *p)
{
    return pthread_create(&p->thread,NULL,produce,p)==0;
}

int producer_wait(producer *p,unsigned id)
{
    uint64_t start=now_us();
    while (READ(p->ready[id%2])!=id+1) {
        if (READ(p->error) || now_us()-start>2000000) return 0;
        pause_us(100);
    }
    return 1;
}

void producer_release(producer *p,unsigned id)
{
    WRITE(p->ready[id%2],0);
}

int producer_stop(producer *p)
{
    WRITE(p->stop,1);
    return pthread_join(p->thread,NULL)==0;
}
