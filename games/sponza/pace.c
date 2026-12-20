#include "pace.h"
#include "../../src/radv/pacing.h"
#include <stdio.h>
#include <string.h>
#ifdef SP_PS5
#include <ps5platform/kernel.h>
#endif

typedef uint64_t record[25];
static record samples[SP_PACE_CAPACITY];
static unsigned count, dropped, waiting;
enum { FG_CPU_DELAY=8250, FG_DIRECT_DELAY=10000 };
static struct radv_pacing fg={FG_CPU_DELAY,FG_CPU_DELAY};

void sp_pace_direct(int direct)
{
    radv_pacing_limit(&fg,direct ? FG_DIRECT_DELAY : FG_CPU_DELAY);
}

void sp_pace_midpoint(uint64_t now, uint64_t real_flip)
{
    /* Target submission 1.18 ms before a 59.94 Hz refresh. Return lost
     * margin immediately and reclaim it slowly, tolerating 0.2 ms jitter. */
    radv_pacing_feedback(&fg,now,real_flip,15500,200,100);
}

unsigned sp_sample_wait(uint64_t now, uint64_t flip, int capped,
                        int pending_real, int hold, int native_aa)
{
    /* One queued real flip or hold, two 16.68 ms refreshes to the next
     * submission deadline. Leave ~23.37 ms direct, ~25.12 ms with CPU tiling. */
    if (!capped || (!pending_real && !hold)) return 0;
    unsigned offset=hold ? (native_aa ? 9000u : 17800u) : fg.delay;
    return radv_pacing_wait(now,flip,offset);
}

void sp_pace_clear(void)
{
    count=dropped=waiting=0;
    fg=(struct radv_pacing){FG_CPU_DELAY,FG_CPU_DELAY};
}

unsigned sp_pace_count(void)
{
    return count;
}

void sp_pace_submit(unsigned tag, unsigned mode, unsigned camera, unsigned generated,
                    unsigned reset, uint64_t input_us, uint64_t submit_us)
{
    if (waiting || count==SP_PACE_CAPACITY || submit_us<input_us) {
        ++dropped;
        return;
    }
    const uint64_t values[]={tag,mode,camera,generated,reset,input_us,submit_us};
    memcpy(samples[count],values,sizeof values);
    waiting=1;
}

void sp_pace_confirm(const uint64_t status[16], uint64_t observed_us)
{
    /* Only the marker at word 3 is documented by the local platform header.
     * Preserve other fields without assigning units or clock domains. */
    if (!waiting || !status || status[3]!=samples[count][0]) return;
    uint64_t ticks=0;
#ifdef SP_PS5
    ticks=sceKernelReadTsc();
#endif
    waiting=0;
    if (observed_us<samples[count][6]) {
        ++dropped;
        return;
    }
    samples[count][7]=observed_us;
    memcpy(&samples[count][8],status,16*sizeof *status);
    samples[count][24]=ticks;
    ++count;
}

unsigned sp_pace_write(const char *path)
{
    if (!path || waiting || !count) return 0;
    FILE *f=fopen(path,"wb");
    if (!f) return 0;
    const uint32_t header[]={count,sizeof(record),dropped};
    int ok=fwrite("OSP1",1,4,f)==4 && fwrite(header,1,sizeof header,f)==sizeof header &&
           fwrite(samples,sizeof(record),count,f)==count;
    return fclose(f)==0 && ok ? count : 0;
}
