#ifndef DRIFT_ADAPTER_H
#define DRIFT_ADAPTER_H
#ifndef OF_ENABLE_RADV
#define OF_ENABLE_RADV
#endif
#include <openframe/fsr31.h>

typedef struct drift_platform {
    uint64_t (*now)(void);
    void (*sleep)(unsigned us);
    void (*prepare)(const uint32_t *pixels);
    int (*show)(unsigned tag);
    int (*shown)(unsigned tag);
    void (*log)(const char *);
} drift_platform;

int drift_run(of_fsr_radv_session *, const drift_platform *, of_fsr_mode);
#endif
