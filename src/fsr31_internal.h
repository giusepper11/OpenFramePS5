#ifndef OPENFRAME_FSR31_INTERNAL_H
#define OPENFRAME_FSR31_INTERNAL_H
#include <openframe/fsr31.h>

typedef struct of_history {
    of_fsr_extent render, display;
    of_fsr_mode mode;
    uint64_t time_us, id;
} of_history;

typedef struct of_dispatch {
    float delta_ms, scale[2], near_z, far_z;
    int reset, generate;
} of_dispatch;

of_fsr_status of_prepare(const of_fsr_config *config, uint32_t modes,
                         const of_history *history, const of_fsr_frame *frame,
                         of_dispatch *out);

/* One backend instance per view. A nonzero ticket covers all GPU and
 * display consumers, including work submitted before a recording failure. */
typedef struct of_backend {
    void *user;
    uint32_t modes;
    of_fsr_status (*ready)(void *, void *, uint64_t);
    of_fsr_status (*record)(void *, const of_fsr_frame *, const of_dispatch *, uint64_t *);
    of_fsr_status (*poll)(void *, uint64_t);
    void (*release)(void *);
    of_fsr_status (*validate)(void *, const of_fsr_frame *, const of_dispatch *);
} of_backend;

of_fsr_status of_create_backend(const of_fsr_config *, const of_backend *, of_fsr_context **);
#endif
