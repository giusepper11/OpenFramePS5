/* Perspective software renderer. A travelling camera, a ground plane and
 * rows of disjoint extruded buildings, drawn in depth order. BGRA8 sRGB. */
#ifndef OF_AVENUE_H
#define OF_AVENUE_H
#include <stdint.h>
static inline void span6(uint32_t *row,int left,int right,unsigned color)
{
    if(left<0) left=0;
    if(right>LAB_W) right=LAB_W;
    for(int x=left;x<right;x++) row[x]=color;
}
static inline void rect6(uint32_t *p,int l,int t,int r,int b,unsigned c)
{
    if(r<=0 || l>=LAB_W || b<=0 || t>=LAB_H) return;
    if(t<0)t=0;
    if(b>LAB_H)b=LAB_H;
    for(int y=t;y<b;y++)span6(p+y*LAB_W,l,r,c);
}
static inline unsigned blend6(unsigned a,unsigned b,unsigned t)
{
    unsigned u=256-t;
    return 0xff000000|((((a&0xff00ff)*u+(b&0xff00ff)*t)>>8)&0xff00ff)|
        ((((a&0xff00)*u+(b&0xff00)*t)>>8)&0xff00);
}
static void avenue(uint32_t *p,unsigned id)
{
    float s=(int)(id%360)/90.f-2.f;
    float cam=1.2f*s*(2.f-(s<0?-s:s));
    float travel=id*.2734375f;
    const int h=476;
    const float f=1050.f;
    for(int y=0;y<LAB_H;y++) {
        uint32_t *r=p+y*LAB_W;
        if(y<=h){
            span6(r,0,LAB_W,blend6(0x233262,0xffb590,(unsigned)y*256/h));
            int dy=y-348, x=110*110-dy*dy;
            if(x>0){int a=0;while((a+1)*(a+1)<=x)a++;span6(r,1240-a,1241+a,0xffffe3a3);}
        }else{
            float z=2.1f*f/(y-h), k=f/z;
            int c=960-(int)(k*cam),edge=(int)(k*5);
            span6(r,0,LAB_W,0xff514252);
            span6(r,c-edge,c+edge,blend6(0x1d2439,0x614758,((int)(z+travel)*13u)%32u));
            int w=1+(int)(k*.065f);
            for(int j=-1;j<=1;j+=2){
                int a=c+j*(int)(k*4.67f),b=c+j*(int)(k*1.62f);
                span6(r,a-w,a+w,0xffde905b);
                if((int)(z+travel)%7<3)span6(r,b-w,b+w,0xffd9d3cc);
            }
        }
    }
    int level=(int)(travel/12.f);
    for(int i=level+22;i>=level-1;--i)for(int side=-1;side<=1;side+=2){
        float z=12.f*i-travel, farz=z+10;
        if(farz<=1)continue;
        unsigned seed=((unsigned)i*1709u+(side>0?1987u:577u))*2654435761u;
        float x=side*(6.4f+(seed%5)*.48f)-cam, top=5.f+((seed>>9)%24);
        unsigned fog=(unsigned)(farz*.69f);
        unsigned wall=blend6(side>0?0x1e2742:0x563757,0xffbd9d,fog);
        unsigned face=blend6(side>0?0x624562:0x322b4d,0xffbd9d,fog);
        unsigned glow=blend6((seed&4)?0xffc275:0x53c9d1,0xffbd9d,fog);
        int right=960+(int)(f*x/farz),left=960+(int)(f*x/(z>1?z:1));
        if(side<0){int a=left;left=right;right=a;}
        if(left<0)left=0;
        if(right>LAB_W)right=LAB_W;
        /* Project side walls in horizontal spans, clipping top and base. */
        for(int y=0;y<LAB_H && left<right;y++){
            float k=y<h?(h-y)/top:(y-h)/2.1f;
            int limit=960+(int)(x*k),l=left,r=right;
            if(side>0 && l<limit)l=limit;
            if(side<0 && r>limit)r=limit;
            span6(p+y*LAB_W,l,r,wall);
        }
        for(int j=0;j<5;j++){
            float d=z+1.f+j*2.f;
            if(d<=1)continue;
            int a=960+(int)(f*x/d),b=960+(int)(f*x/(d+1.1f));
            if(a>b){int t=a;a=b;b=t;}
            if(a>=LAB_W||b<=0)continue;
            for(float y=.6f;y+1.3f<top;y+=3.f)
                rect6(p,a,h-(int)(f*(y+1.3f)/(d+1.1f)),b,h-(int)(f*y/d),glow);
        }
        if(z<=1)continue;
        float k=f/z;
        int l=960+(int)(k*x),r=l+side*(int)(k*10);
        if(l>r){int a=l;l=r;r=a;}
        int t=h-(int)(top*k);
        rect6(p,l,t,r,h+(int)(2.1f*k),face);
        rect6(p,l,t,r,t+1+(int)(k*.16f),glow);
        for(float y=.6f;y+1.3f<top;y+=3.f)
            for(int j=0;j<4;j++)if((seed>>(j+(int)y))&1)
                rect6(p,l+(int)((j*2.4f+.4f)*k),h-(int)((y+1.3f)*k),
                      l+(int)((j*2.4f+1.9f)*k),h-(int)(y*k),glow);
    }
}
#endif
