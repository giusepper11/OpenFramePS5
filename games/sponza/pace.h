#ifndef SP_PACE_H
#define SP_PACE_H

#include <stdint.h>

/* Single presentation thread, one outstanding flip. input_us is the source
 * frame sample time. A midpoint shares that sample but blends two frames. */
enum { SP_PACE_CAPACITY=8192 };
enum { SP_REAL=0, SP_MID=1, SP_HOLD=2 };
/* Select the previous frame's presentation path before sampling. */
void sp_pace_direct(int direct);
/* Time from the last confirmed flip to poll input for the next pair. */
unsigned sp_sample_wait(uint64_t now, uint64_t flip, int capped,
                        int pending_real, int hold, int native_aa);
/* Update the next FG pair's sampling delay immediately before midpoint
 * submission. Both timestamps are on the process microsecond clock. */
void sp_pace_midpoint(uint64_t now, uint64_t real_flip);
void sp_pace_clear(void);
void sp_pace_submit(unsigned tag, unsigned mode, unsigned camera, unsigned generated,
                    unsigned reset, uint64_t input_us, uint64_t submit_us);
void sp_pace_confirm(const uint64_t status[16], uint64_t observed_us);
unsigned sp_pace_count(void);
/* Call after retiring the final flip. Returns the count, or zero on failure.
 * OSP1 (little endian) has a 16-byte header (magic, 32-bit count, record
 * bytes, dropped count). Each record contains 25 unsigned 64-bit words:
 * seven submit arguments, observed_us, status[0..15], observation TSC. */
unsigned sp_pace_write(const char *path);

#endif
