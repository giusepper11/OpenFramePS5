/* Run once in the producer directory and once with no visible backing file. */
#include "bridge.h"
#include <stdlib.h>
#include <stdio.h>
int main(int argc,char **argv)
{
    if (argc!=2 || bridge_connect()!=atoi(argv[1])) return 1;
    uint32_t *frame=malloc(BR_BYTES);
    if (!frame || bridge_finish() || bridge_receive(1,frame)) return 1;
    for (unsigned n=1;n<=3;n++) {
        if (!bridge_receive(n-1,frame) || bridge_receive(n-1,frame)) return 1;
        for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
            unsigned b=(y*LAB_W+x+13*n)%256,g=(y+3*n)%256,r=(x/8+7*n)%256;
            if (frame[y*LAB_W+x]!=0xff000000u+(r<<16)+(g<<8)+b) return 1;
        }
    }
    if (!bridge_finish()) return 1;
    printf("checked route=%d pixels=%d\n",bridge_mode(),3*LAB_W*LAB_H);
    bridge_close();
    free(frame);
    return 0;
}
