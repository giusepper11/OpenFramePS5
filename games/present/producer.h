#ifndef PRESENT_PRODUCER_H
#define PRESENT_PRODUCER_H
#include "lab.h"
#include <pthread.h>

typedef struct {
    pthread_t thread;
    unsigned stop, ready[2], scene;
#ifdef LAB_PORTABLE17
    unsigned load_period;
#endif
    int error;
#ifdef LAB_SHARED5
    unsigned gated;
    uint64_t due[LAB_PAIRS+1];
#endif
    uint64_t produced[LAB_PAIRS+1];
    uint32_t render[LAB_PAIRS+1];
    unsigned blocked, late;
} producer;

int producer_start(producer *p);
int producer_wait(producer *p,unsigned id);
void producer_release(producer *p,unsigned id);
int producer_stop(producer *p);
#endif
