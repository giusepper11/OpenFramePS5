#include <stdio.h>
#include <string.h>
#include "lab.h"
#include "avenue.h"
static uint32_t image[2][LAB_W*LAB_H];
int main(void){
 unsigned equal=0,same=0; uint32_t prev=0;
 for(unsigned i=0;i<=LAB_PAIRS;i++){
    uint32_t *p=image[i%2]; avenue(p,i);
    uint32_t h=2166136261u;
    for(unsigned y=90;y<LAB_H;y+=180)for(unsigned x=120;x<LAB_W;x+=240)
        h=(h^p[y*LAB_W+x])*16777619u;
    if(i&&prev==h)equal++;
    if(i&&!memcmp(p,image[1-i%2],sizeof image[0]))same++;
    prev=h;
 }
 printf("pairs=%d same_grid=%u same_entire_frame=%u last=%08x\n",LAB_PAIRS,equal,same,prev);
 return same!=0;
}
