#ifndef LAB_LOAD52_H
#define LAB_LOAD52_H

#if defined(LAB_SOAK59)
#define LAB_WINDOWS52 48
#elif defined(LAB_RAMP51)
#define LAB_WINDOWS52 22
#elif defined(LAB_BURST51)
#define LAB_WINDOWS52 16
#else
#define LAB_WINDOWS52 6
#endif

static inline unsigned lab_target52(unsigned id)
{
#if defined(LAB_RAMP51)
    static const unsigned targets[] = {0,20,24,25,25,25,27,27,27,30,30,32,
                                       25,25,24,24,20,20,20,20,20,0};
#elif defined(LAB_BURST51) || defined(LAB_SOAK59)
    static const unsigned targets[] = {20,32,20,30,24,20,27,27,20,20,20,20,
                                       20,20,20,0};
#else
    static const unsigned targets[] = {0,0,0,0,0,0};
#endif
    if (!id || id > LAB_WINDOWS52 * 60u) return 0;
    return targets[((id - 1u) / 60u) % (sizeof targets / sizeof *targets)] * 1000u;
}
#endif
