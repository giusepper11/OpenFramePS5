#ifndef OPENFRAME_LAB34_STREAM_H
#define OPENFRAME_LAB34_STREAM_H
#include "provider.h"

/* One ready frame per call. The first one has already been displayed.
 * Further frames provide a recording command buffer and a free target. */
typedef struct {
    struct final_surface color;
    VkCommandBuffer cmd;
    const struct radv_resource *mid;
    const struct final_surface *fixed_hud;
} x2_frame;

typedef struct {
    x2_provider owner; /* acquire is unused for single-frame producers */
    int (*next)(void *,x2_frame *);
    void (*retire)(void *,uint64_t session,uint64_t sequence);
} x2_stream;

/* The owner calls this on a dedicated, serialized rendering path.
 * next returns 1 for a lease, 0 for end, or a negative error. Keep the
 * color and its descriptor alive until retire. drain handles every lease
 * still outstanding on exit, including the last real scanout. */
int lab34_serve(int app,x2_stream *stream,unsigned *pairs);
int lab34_target(int app);
int lab34_request(int app,unsigned *pairs);
int lab34_wait(int app,unsigned *pairs,unsigned *attempts);
int lab34_session(int app,x2_provider *owner,x2_stream *stream,unsigned *pairs);
enum { LAB34_ABSENT=2, LAB34_UNDRAINED=3, LAB34_FAILED=4, LAB34_PROTOCOL=5,
       LAB34_TIMEOUT=6, LAB34_TRANSPORT=7, LAB34_MAX_PAIRS=120 };
#endif
