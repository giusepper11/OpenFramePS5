#include "game.h"
#include <stdio.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)
static float rgba[64*64*4], depth[64*64], motion[64*64*2], display[128*128*4], hud[128*128*4];
int main(void)
{
    drift_game g;
    drift_init(&g);
    for (unsigned i=0;i<448;++i) {
        REQUIRE(!drift_step(&g,drift_replay(i)) && !g.crashed);
        if (!i) {
            drift_render(&g,rgba,depth,motion,display,hud);
            REQUIRE(g.x==31 && motion[2*(48*64+31)]==1 && motion[1]==-1);
            REQUIRE(depth[64*2+10]==.4f && hud[3]>.8f && !hud[4*(64*128+64)+3]);
            for (unsigned y=0;y<128;++y) for (unsigned x=0;x<128;++x)
                for (unsigned c=0;c<4;++c)
                    REQUIRE(display[4*(y*128+x)+c]==rgba[4*((y/2)*64+x/2)+c]);
        }
    }
    REQUIRE(g.score==8 && g.best==8);
    REQUIRE(drift_step(&g,DRIFT_RESTART) && g.tick==0 && g.best==8);
    for (unsigned i=0;i<45;++i) drift_step(&g,DRIFT_RIGHT);
    REQUIRE(g.crashed && g.score==0);
    drift_step(&g,DRIFT_LEFT);
    REQUIRE(g.tick==45 && g.previous_x==g.x);
    return 0;
}
