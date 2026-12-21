#ifndef PRESENT_ADAPTIVE_H
#define PRESENT_ADAPTIVE_H
#include "../../include/openframe/pacing.h"

typedef of_pacing_pacer lab_pacer;
#define lab_next_delay of_pacing_next_delay
#define lab_guarded_delay of_pacing_guarded_delay
#endif
