#include "game.h"
#include <stdio.h>

static float rgba[64*64*4], depth[64*64], motion[64*64*2];

int main(void)
{
    drift_game g;
    char line[128];
    drift_init(&g);
    for (;;) {
        drift_render(&g,rgba,depth,motion,NULL,NULL);
        printf("\nDRIFT GATE     SCORE %u     BEST %u%s\n",
               g.score,g.best,g.crashed?"     CRASH":"");
        for (unsigned y=0; y<64; y+=2) {
            putchar('|');
            for (unsigned x=0; x<64; ++x) {
                float z = depth[y*64+x];
                putchar(z<.2f?'A':z<.5f?'#':x==10||x==53?'|':x==31?'.':' ');
            }
            puts("|");
        }
        puts("A left, D right, Enter or . coast, R restart, Q quit. Enter a sequence to advance several ticks.");
        if (!fgets(line,sizeof line,stdin)) break;
        if (line[0]=='\n') drift_step(&g,0);
        for (unsigned i=0; line[i] && line[i]!='\n'; ++i) {
            switch (line[i]) {
            case 'a': case 'A': drift_step(&g,DRIFT_LEFT); break;
            case 'd': case 'D': drift_step(&g,DRIFT_RIGHT); break;
            case 'r': case 'R': drift_step(&g,DRIFT_RESTART); break;
            case '.': drift_step(&g,0); break;
            case 'q': case 'Q': return 0;
            }
        }
    }
    return 0;
}
