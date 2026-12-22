/* Offline diagnostic. Sample the PQ green channel before each flip and
 * compare it against real-only replays. No capture data leaves the client. */
#include "../display_pattern.h"

enum { GRID_W72=240, GRID_H72=135 };
typedef uint16_t grid72[GRID_H72][GRID_W72];
static grid72 samples72[LAB_PAIRS][2], actual72, previous72;
unsigned half72;

static void sample72(const display *d,unsigned slot,grid72 grid)
{
    uint32_t *pixels=(uint32_t *)((char *)d->base+slot*STRIDE);
    for (unsigned y=0;y<GRID_H72;y++)
        for (unsigned x=0;x<GRID_W72;x++) {
            unsigned at=display_tile(x*16+8,y*16+8,30);
            __asm__ volatile("clflushopt %0" : "+m"(pixels[at]) : : "memory");
        }
    __asm__ volatile("mfence" ::: "memory");
    for (unsigned y=0;y<GRID_H72;y++)
        for (unsigned x=0;x<GRID_W72;x++)
            grid[y][x]=(pixels[display_tile(x*16+8,y*16+8,30)]>>10)&1023;
}

static unsigned changed72(grid72 a,grid72 b,unsigned x0,unsigned x1,
                          unsigned y0,unsigned y1,unsigned limit)
{
    unsigned changed=0;
    for (unsigned y=y0;y<y1;y++)
        for (unsigned x=x0;x<x1;x++) {
            unsigned u=a[y][x],v=b[y][x];
            if (u>v+limit || v>u+limit) ++changed;
        }
    return changed;
}

static int replay72(display *d)
{
    /* The final midpoint is displayed in slot 1. Slot 0 is retired.
     * Replay without presenting or submitting anything to the interpolator.
     * Both camera and baked object transforms advance by half a tick. */
    unsigned real_errors=0;
    for (half72=0;half72<2;half72++) {
        unsigned max_jump=0,max_mid=0,jump_at=0,mid_at=0;
        for (unsigned i=0;i<LAB_PAIRS;i++) {
            int rc=i?launch69(i):0;
            if (!rc) rc=gpu_source(ORBIT,i);
            lab_frame real={0,0,i,i,REAL};
            if (!rc) rc=gpu_render(&real);
            if (rc) { LOG("control error=%d\n",rc); return rc<0?-1:0; }
            sample72(d,0,actual72);
            if (!half72)
                real_errors+=changed72(actual72,samples72[i][0],0,GRID_W72,0,GRID_H72,0);
            unsigned jump=i?changed72(actual72,previous72,110,163,0,23,64):0;
            unsigned mid=changed72(actual72,samples72[i][half72],110,163,0,23,64);
            unsigned door=changed72(actual72,samples72[i][half72],34,94,72,94,64);
            if (jump>max_jump) { max_jump=jump; jump_at=i; }
            if (mid>max_mid) { max_mid=mid; mid_at=i; }
            if (i%20==0 || i>=110)
                LOG("control half=%u id=%u ceiling_jump=%u ceiling_delta=%u door_delta=%u\n",
                    half72,i,jump,mid,door);
            memcpy(previous72,actual72,sizeof actual72);
        }
        LOG("control half=%u jump_max=%u at=%u delta_max=%u at=%u\n",
            half72,max_jump,jump_at,max_mid,mid_at);
    }
    LOG("control real_changed=%u checked=%u\n",real_errors,LAB_PAIRS*GRID_W72*GRID_H72);
    return !real_errors;
}
