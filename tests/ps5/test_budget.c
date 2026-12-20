/* Synthetic counters and ranges only. */
#include "budget.h"
#include <assert.h>
#include <stdio.h>

static int32_t result;
static int64_t offset;
static size_t length;
static unsigned calls;

static int32_t direct(int64_t low,int64_t high,size_t alignment,int64_t *start,size_t *bytes)
{
    assert(!low && high==131072 && alignment==65536);
    ++calls;
    *start=offset;
    *bytes=length;
    return result;
}

static int32_t flexible(size_t *bytes)
{
    *bytes=4096;
    return result;
}

int main(void)
{
    assert(radv_budget_fits(64,32,32));
    assert(!radv_budget_fits(64,32,33));
    assert(!radv_budget_fits(64,65,0));
    assert(!radv_budget_fits(0,UINT64_MAX,1));
    assert(radv_budget_fits(0,0,UINT64_MAX));
    struct radv_budget_sample s=radv_budget_read(0,65536,direct,flexible);
    assert(!calls && !s.queried && s.largest==-1 && s.flexible==4096);
    result=-12;
    s=radv_budget_read(131072,65536,direct,flexible);
    assert(calls==1 && s.queried && s.direct_rc==-12 && s.largest==-1 && s.flexible==-1);
    result=0;
    assert(radv_budget_read(131072,65536,direct,flexible).largest==0);
    offset=65536;
    length=65536;
    assert(radv_budget_read(131072,65536,direct,flexible).largest==65536);
    offset=1;
    assert(radv_budget_read(131072,65536,direct,flexible).largest==-1);
    offset=65536;
    length=SIZE_MAX;
    assert(radv_budget_read(131072,65536,direct,flexible).largest==-1);
    puts("Synthetic budget and memory query checks passed");
    return 0;
}
