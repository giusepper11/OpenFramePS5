#ifndef OF_PRESENT_LAB_H
#define OF_PRESENT_LAB_H
#include <stdint.h>
#ifdef LAB_GPU7
#define LAB_IMPORT6 1
#endif

enum { LAB_W=1920, LAB_H=1080, LAB_COLS=15, LAB_WORDS=LAB_COLS*9*16384,
#if defined(LAB_SOURCE79)
       LAB_PAIRS=9000,
#elif defined(LAB7_SMOKE) && defined(LAB_RECOVERY13)
       LAB_PAIRS=3,
#elif defined(LAB7_SMOKE)
       LAB_PAIRS=2,
#elif defined(LAB_BENCH9)
       LAB_PAIRS=5400,
#elif defined(LAB_DUAL7) && !defined(LAB_HOST)
       LAB_PAIRS=1800,
#else
       LAB_PAIRS=120,
#endif
       LAB_SAMPLES=2*LAB_PAIRS };
#ifdef LAB_VIEWER
#if defined(LAB_RENDERER8) && !defined(SP_HANGAR)
#define LAB_NAME "SPONZA"
#elif defined(LAB_RENDERER8)
#define LAB_NAME "HANGAR RT"
#elif defined(LAB_GPU7)
#define LAB_NAME "ORBIT GPU"
#elif defined(SP_HANGAR)
#define LAB_NAME "HANGAR RT"
#else
#define LAB_NAME "SPONZA"
#endif
#endif
enum lab_scene { ORBIT, COAST, SCENES };
enum lab_mode { DIRECT, BUFFERED, PACED, MODES };
enum lab_kind { REAL, MID, HOLD };

typedef struct {
    unsigned tag, slot, a, b;
    enum lab_kind kind;
} lab_frame;

typedef struct {
    unsigned buffers, first_tag, shown, enabled;
    unsigned scene, mode, first_slot;
    lab_frame pending;
} lab_session;

/* One outstanding flip. Mode changes take effect on the next complete pair. */
int lab_plan(lab_session *s, unsigned enabled);
int lab_confirm(lab_session *s, unsigned tag);
void lab_overlay(uint32_t *dst,const lab_session *s);
#ifdef LAB_VIEWER
unsigned lab_signature(const uint32_t *dst);
#ifdef LAB_NGP
unsigned lab_distinct(void);
#endif
#endif
unsigned lab_check(const uint32_t *dst,const lab_frame *f,unsigned scene);
uint64_t lab_deadline(unsigned id);
unsigned lab_percentile(uint32_t *values, unsigned count, unsigned percent);
#endif
