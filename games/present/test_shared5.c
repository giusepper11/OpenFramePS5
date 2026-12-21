#include "bridge.h"
#include "producer.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static uint32_t frame[2][LAB_W*LAB_H];
static uint64_t now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000000ull+t.tv_nsec/1000;
}
int gpu_source(unsigned scene,unsigned id)
{
    if (scene || !bridge_receive(id,frame[id%2])) return 1;
    return 0;
}
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"failure line %d\n",__LINE__); return 1; } } while (0)
int main(int argc,char **argv)
{
    CHECK(argc==2 && bridge_connect()==atoi(argv[1]));
    CHECK(!bridge_finish() && !bridge_receive(1,frame[0]));
    producer p={.gated=1};
    CHECK(producer_start(&p));
    for (unsigned id=0;id<BR_COUNT;id++) {
        CHECK(producer_wait(&p,id));
        unsigned n=id+1;
        for (unsigned i=0;i<LAB_W*LAB_H;i++) {
            unsigned b=(i+13*n)%256,g=(i/LAB_W+3*n)%256,r=(i%LAB_W/8+7*n)%256;
            CHECK(frame[id%2][i]==0xff000000u+(r<<16)+(g<<8)+b);
        }
        if (id) producer_release(&p,id-1);
        if (n<BR_COUNT) __atomic_store_n(&p.due[n],now()+500,__ATOMIC_RELEASE);
    }
    CHECK(producer_stop(&p) && !p.error && bridge_finish());
    printf("route=%d last=%08x frames=%d\n",bridge_mode(),bridge_signature(frame[0]),BR_COUNT);
    CHECK(bridge_signature(frame[0])==0x39618f35u);
    bridge_close();
    return 0;
}
