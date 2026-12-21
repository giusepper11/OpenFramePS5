#include "stage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static void wait43(void)
{
    struct timespec t={0,1000000};
    nanosleep(&t,NULL);
}

int test43_start(int app,unsigned count)
{
    pid_t pid=fork();
    assert(pid>=0);
    if (pid) return pid;
    of43_stream s={0},other={0};
    assert(of43_create(&s,app,0,0)==OF43_INVALID);
    assert(of43_create(&s,app,1,0)==OF43_OK);
    assert(of43_create(&other,app,2,0)==OF43_IO);
    assert(of43_open(&other,app,1)==OF43_WAIT);
    FILE *clip=fopen(getenv("TEST_CLIP"),"rb");
    assert(clip);
    for (unsigned n=0;n<count;n++) {
        uint32_t *pixels;
        assert(of43_begin(&s,n+1,&pixels)==OF43_INVALID);
        assert(of43_begin(&s,n,&pixels)==OF43_OK);
        assert(fread(pixels,1,OF43_BYTES,clip)==OF43_BYTES);
        assert(of43_commit(&s)==OF43_OK && of43_commit(&s)==OF43_INVALID);
        for (unsigned j=0;j<20000 && !of43_idle(&s);j++) wait43();
        if (!of43_idle(&s)) { of43_close(&s); _exit(1); }
    }
    assert(!fclose(clip) && of43_close(&s)==OF43_OK);
    _exit(0);
}

void test43_read(int app,VkDevice device,const struct radv_resource *buffer,void *mapped,FILE *reference)
{
    static of43_stream s;
    static unsigned n;
    static uint32_t expected[OF43_WIDTH*OF43_HEIGHT];
    extern unsigned test_pairs;
    if (!n) {
        for (unsigned j=0;j<5000 && of43_open(&s,app,0)==OF43_WAIT;j++) wait43();
        assert(s.page && s.session==1);
    }
    struct final_surface dst={device,buffer,1,n,OF43_WIDTH,OF43_HEIGHT,
                              OF43_WIDTH*4,VK_FORMAT_B8G8R8A8_SRGB,1};
    assert(of43_stage(&s,device,&dst,mapped,OF43_BYTES-1)==OF43_INVALID);
    dst.sequence++;
    assert(of43_stage(&s,device,&dst,mapped,OF43_BYTES)==OF43_INVALID);
    dst.sequence--;
    int rc=OF43_WAIT;
    for (unsigned j=0;j<5000 && rc==OF43_WAIT;j++) {
        rc=of43_stage(&s,device,&dst,mapped,OF43_BYTES);
        if (!rc) wait43();
    }
    assert(rc==OF43_OK && fread(expected,1,OF43_BYTES,reference)==OF43_BYTES);
    assert(!memcmp(mapped,expected,OF43_BYTES));
    if (++n==test_pairs+1) {
        assert(of43_close(&s)==OF43_OK);
        printf("Lab 43: %u shared frames matched the independent clip\n",n);
    }
}
