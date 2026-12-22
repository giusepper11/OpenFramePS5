#ifndef LAB_AUTO51_H
#define LAB_AUTO51_H

typedef struct {
    unsigned level;
    unsigned stable_windows;
} lab_auto51;

/* Zero initialization starts at 2160p. A return of zero selects DIRECT. */
static inline unsigned lab_auto51_update(lab_auto51 *p, unsigned render95_us,
                                         unsigned late, unsigned pairs)
{
    static const unsigned heights[] = {2160, 1440, 1080, 0};
    static const unsigned downgrade_us[] = {24500, 26000, 28000};
    unsigned limit = 0;

    if (pairs < 60)
        return heights[p->level];

    /* Each measured window includes a producer restart. */
    if (late)
        --late;

    while (limit < 3 && render95_us >= downgrade_us[limit])
        ++limit;
    if (late && p->level < 3 && limit <= p->level)
        limit = p->level + 1;

    if (limit > p->level) {
        p->level = limit;
        p->stable_windows = 0;
    } else if (p->level && !late && render95_us &&
               render95_us < downgrade_us[p->level - 1] - 1500) {
        if (++p->stable_windows == 2) {
            --p->level;
            p->stable_windows = 0;
        }
    } else {
        p->stable_windows = 0;
    }
    return heights[p->level];
}

#endif
