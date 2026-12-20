#ifndef OPENFRAME_FG_H
#define OPENFRAME_FG_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct of_fg_context of_fg_context;
/* The ceiling and peak cover owned GPU resources only. */
uint64_t of_fg_budget(void);
uint64_t of_fg_peak(const of_fg_context *);
/* Call only after the host has observed completion of this recording. */
int of_fg_complete(of_fg_context *);
/* No waits. Retire or discard the command buffer before releasing resources. */
void of_fg_destroy(of_fg_context *);
#ifdef __cplusplus
}
#endif
#endif
