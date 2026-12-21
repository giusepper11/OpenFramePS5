#ifndef PRESENT_ADAPTIVE_H
#define PRESENT_ADAPTIVE_H

typedef struct {
    unsigned work[8], cursor, delay;
    unsigned margin, maximum, misses, stable;
} lab_pacer;

/* Microseconds. Reserve 767 us of two refreshes for submission and jitter.
 * A late start can miss a refresh, so advance immediately and retreat slowly.
 * Keep a floor for bursts that cannot fit even with an immediate start. */
static unsigned lab_next_delay(lab_pacer *p,unsigned render,unsigned mid)
{
    unsigned peak=0;
    p->work[p->cursor++%8]=(render>=25600 || mid>=25600-render)?25600:render+mid;
    for (unsigned i=0;i<8;i++) if (p->work[i]>peak) peak=p->work[i];
    unsigned target=32600-peak;
    if (target>16000) target=16000;
    unsigned limit=p->delay?p->delay+500:7500;
    p->delay=target<limit?target:limit;
    return p->delay;
}

/* Lab 12. Feedback refers to the previous REAL and current MID flips.
 * The first MID follows a seed and has no scheduled producer offset. */
static inline unsigned lab_guarded_delay(lab_pacer *p,unsigned render,unsigned mid,int late)
{
    unsigned previous=p->delay;
    unsigned target=lab_next_delay(p,render,mid);
    if (previous && late) {
        ++p->misses;
        p->stable=0;
        if (p->margin<1500) p->margin+=500;
        if (p->margin>1500) p->margin=1500;
        if (p->maximum<p->margin) p->maximum=p->margin;
    } else if (p->margin && ++p->stable==60) {
        p->stable=0;
        p->margin-=125;
    }
    /* Stay near the measured full RT baseline until heavy work ages out. */
    unsigned ceiling=16000;
    for (unsigned i=0;i<8;i++) if (p->work[i]>=20000) ceiling=7700;
    if (previous && late) ceiling=7500;
    ceiling=ceiling>7000+p->margin?ceiling-p->margin:7000;
    if (target>ceiling) target=ceiling;
    p->delay=target;
    return target;
}
#endif
