/* Compare two private Lab 65 captures. Optional PPM shows PQ code values,
 * not tone-mapped luminance. Rows: reference, candidate, absolute error x32. */
#include "../display_pattern.h"
#include "video46.h"
#include <stdio.h>
#include <stdlib.h>

enum { W=3840,H=2160,STEP=4 };
static uint32_t a[VIDEO46_WORDS],b[VIDEO46_WORDS];
static unsigned char preview[3][H/STEP][W/STEP][3];

static int compare(unsigned mid)
{
    unsigned changed=0,over=0,max=0,peak_x=0,peak_y=0;
    uint64_t sum=0;
    for (unsigned y=0;y<H;y++) for (unsigned x=0;x<W;x++) {
        unsigned i=display_tile(x,y,30);
        if ((a[i]>>30)!=3 || (b[i]>>30)!=3) return 0;
        unsigned worst=0;
        for (unsigned c=0;c<3;c++) {
            unsigned shift=20-10*c;
            int u=(a[i]>>shift)&1023,v=(b[i]>>shift)&1023;
            unsigned d=(unsigned)abs(u-v);
            sum+=d;
            if (d>worst) worst=d;
            if (mid && !(x%STEP) && !(y%STEP)) {
                preview[0][y/STEP][x/STEP][c]=(unsigned char)(u>>2);
                preview[1][y/STEP][x/STEP][c]=(unsigned char)(v>>2);
                preview[2][y/STEP][x/STEP][c]=(unsigned char)(d>31?255:d*8);
            }
        }
        if (worst>max) { max=worst; peak_x=x; peak_y=y; }
        changed+=worst>0;
        over+=worst>1;
    }
    printf("%s pixels=%u changed=%u over_one=%u mean_abs_rgb=%.8f max=%u at=%u,%u\n",
           mid?"MID":"REAL",W*H,changed,over,(double)sum/(3*W*H),max,peak_x,peak_y);
    return 1;
}

int main(int argc,char **argv)
{
    if (argc!=3 && argc!=4) return 2;
    FILE *f=fopen(argv[1],"rb"),*g=fopen(argv[2],"rb");
    if (!f || !g) return 1;
    for (unsigned mid=0;mid<2;mid++)
        if (!fread(a,sizeof a,1,f) || !fread(b,sizeof b,1,g) || !compare(mid)) return 1;
    if (fgetc(f)!=EOF || fgetc(g)!=EOF || ferror(f) || ferror(g)) return 1;
    fclose(f);
    fclose(g);
    if (argc==4) {
        FILE *out=fopen(argv[3],"wb");
        if (!out || fprintf(out,"P6\n%u %u\n255\n",W/STEP,3*H/STEP)<0 ||
            !fwrite(preview,sizeof preview,1,out) || fclose(out)) return 1;
    }
    return 0;
}
