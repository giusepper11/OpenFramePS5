/* Synthetic markers and microseconds. Run in an isolated output directory. */
#include "pace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    assert(sp_sample_wait(12500,10000,1,1,0,0)==5750);
    assert(!sp_sample_wait(18250,10000,1,1,0,0));
    assert(!sp_sample_wait(12000,10000,0,1,0,0));
    assert(!sp_sample_wait(12000,13000,1,1,0,0));
    assert(!sp_sample_wait(12000,10000,1,0,0,0));
    sp_pace_midpoint(26000,10000);
    assert(sp_sample_wait(12500,10000,1,1,0,0)==5250);
    sp_pace_midpoint(25400,10000);
    sp_pace_midpoint(10000,10500);
    sp_pace_midpoint(25400,0);
    assert(sp_sample_wait(12500,10000,1,1,0,0)==5250);
    sp_pace_midpoint(UINT64_MAX,10000);
    assert(!sp_sample_wait(10000,10000,1,1,0,0));
    assert(sp_sample_wait(13000,10000,1,0,1,0)==14800);
    assert(sp_sample_wait(13000,10000,1,0,1,1)==6000);
    sp_pace_midpoint(25000,10000);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==100);
    for (int i=0;i<100;i++) sp_pace_midpoint(25000,10000);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==8250);
    sp_pace_direct(1);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==8250);
    for (int i=0;i<18;i++) sp_pace_midpoint(25000,10000);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==10000);
    assert(sp_sample_wait(10000,10000,1,0,1,0)==17800);
    assert(!sp_sample_wait(10000,10000,0,1,0,0));
    sp_pace_midpoint(26000,10000);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==9500);
    sp_pace_direct(0);
    assert(sp_sample_wait(10000,10000,1,1,0,0)==8250);
    sp_pace_midpoint(26000,10000);
    const char *path="pace-test.bin";
    uint64_t status[16]={0};
    sp_pace_clear();
    assert(sp_sample_wait(10000,10000,1,1,0,0)==8250);
    assert(!sp_pace_write(path));
    sp_pace_submit(9,3,2,1,0,10,15);
    status[3]=8;
    sp_pace_confirm(status,16);
    assert(!sp_pace_count() && !sp_pace_write(path));
    status[3]=9;
    status[15]=UINT64_MAX;
    sp_pace_confirm(status,20);
    sp_pace_confirm(status,22);
    assert(sp_pace_count()==1);
    sp_pace_submit(10,3,2,0,0,10,21);
    assert(!sp_pace_write(path));
    status[3]=10;
    sp_pace_confirm(status,40);
    sp_pace_submit(11,3,2,0,0,42,41);
    sp_pace_submit(12,3,2,0,0,42,43);
    status[3]=12;
    sp_pace_confirm(status,42);
    assert(!sp_pace_write(NULL));
    assert(sp_pace_write(path)==2);
    FILE *f=fopen(path,"rb");
    char magic[4];
    uint32_t header[3];
    uint64_t rows[2][25];
    assert(f && fread(magic,1,4,f)==4 && !memcmp(magic,"OSP1",4));
    assert(fread(header,sizeof header,1,f)==1);
    assert(header[0]==2 && header[1]==200 && header[2]==2);
    assert(fread(rows,sizeof rows,1,f)==1 && getc(f)==EOF && !fclose(f));
    assert(!remove(path));
    const uint64_t expected[]={9,3,2,1,0,10,15,20};
    assert(!memcmp(rows[0],expected,sizeof expected));
    assert(rows[0][11]==9 && rows[0][23]==UINT64_MAX && !rows[0][24]);
    assert(rows[1][11]==10 && !rows[1][3] && rows[1][7]==40);
    sp_pace_clear();
    for (unsigned i=1;i<=SP_PACE_CAPACITY+1;i++) {
        status[3]=i;
        sp_pace_submit(i,3,6,0,0,i,i+1);
        sp_pace_confirm(status,i+2);
    }
    assert(sp_pace_count()==SP_PACE_CAPACITY);
    sp_pace_clear();
    assert(!sp_pace_count());
    return 0;
}
