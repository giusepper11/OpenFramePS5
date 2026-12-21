/* Standalone Drift Gate source. No OpenFrame, Vulkan or lab dependencies. */
#include "live.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static drift_live app;
static unsigned seen;
static uint32_t grid;

static int present(void *out,const uint32_t *pixels,unsigned id,uint64_t timestamp)
{
    if (id!=seen || timestamp!=((uint64_t)id*1000000+29)/30) return 0;
    ++seen;
    grid=2166136261u;
    for (unsigned y=90;y<DRIFT_HEIGHT;y+=180) for (unsigned x=120;x<DRIFT_WIDTH;x+=240)
        grid=(grid^pixels[y*DRIFT_WIDTH+x])*16777619u;
    return !out || fwrite(pixels,sizeof *pixels,DRIFT_WIDTH*DRIFT_HEIGHT,out)==DRIFT_WIDTH*DRIFT_HEIGHT;
}

int main(int argc,char **argv)
{
    if (argc>2 || (argc==2 && strcmp(argv[1],"--bgra"))) return 2;
#ifdef _WIN32
    if (argc==2 && _setmode(_fileno(stdout),_O_BINARY)<0) return 1;
#endif
    drift_live_start(&app);
    for (unsigned id=0;id<=600;++id) {
        if (!drift_live_frame(&app,((uint64_t)id*1000000+29)/30,present,
                              argc==2?stdout:NULL)) return 1;
        if (id==300 || id==600)
            fprintf(stderr,"tick=%u score=%u grid=%08x\n",app.game.tick,app.game.score,grid);
        if ((id==300 && grid!=0x559a76e2u) || (id==600 && grid!=0x99b2b76au)) return 1;
    }
    return seen!=601 || app.game.tick!=600 || app.game.score!=10 || fflush(stdout)!=0;
}
