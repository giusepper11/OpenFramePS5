#include "live.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Failed: %s\n",#x); return 1; } } while (0)
static drift_live app;
static unsigned calls;
static int sink(void *user,const uint32_t *pixels,unsigned id,uint64_t timestamp)
{
    if (pixels!=app.pixels || id!=calls || timestamp!=*(uint64_t *)user) return 0;
    ++calls;
    return 1;
}

int main(void)
{
    uint64_t time=100000;
    drift_live_start(&app);
    CHECK(drift_live_frame(&app,time,sink,&time) && app.game.tick==0);
    CHECK(!drift_live_frame(&app,time,sink,&time));
    CHECK(!drift_live_frame(&app,time-1,sink,&time));
    time+=10000;
    CHECK(drift_live_frame(&app,time,sink,&time) && app.game.tick==0);
    time+=90000;
    CHECK(drift_live_frame(&app,time,sink,&time) && app.game.tick==3);
    CHECK(calls==3 && app.sequence==3);
    return 0;
}
