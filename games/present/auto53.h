#ifndef LAB_AUTO53_H
#define LAB_AUTO53_H

typedef struct {
    unsigned level;
    unsigned render_history[3];
    unsigned late_history;
    unsigned stable_pairs;
    unsigned age;
} lab_auto53;

/* Zero initialization starts at 2160p. A return of zero selects DIRECT. */
static inline unsigned lab_pressure_update(lab_auto53 *p, unsigned render_us,
                                           unsigned late, unsigned direct_recovery)
{
    static const unsigned heights[] = {2160, 1440, 1080, 0};
    static const unsigned downgrade_us[] = {24500, 26000, 28000};
    unsigned level = p->level;
    unsigned next = level;
    unsigned rung;
    unsigned bits;

    for (rung = level; rung < 3; ++rung) {
        bits = ((p->render_history[rung] << 1) |
                (render_us >= downgrade_us[rung])) & 15u;
        p->render_history[rung] = bits;
        /* The five four-bit histories with at least three threshold hits. */
        if (bits == 7 || bits == 11 || bits == 13 || bits >= 14)
            next = rung + 1;
    }

    if (p->age < 2) {
        ++p->age;
    } else if (level < 3) {
        p->late_history = ((p->late_history << 1) | (late != 0)) & 255u;
        bits = p->late_history;
        /* Sum the eight samples in adjacent groups of two, then four. */
        bits -= (bits >> 1) & 0x55u;
        bits = (bits & 0x33u) + ((bits >> 2) & 0x33u);
        if (next == level && (bits & 15u) + (bits >> 4) >= 4)
            next = level + 1;
    }

    if (next == level && level && !late && render_us &&
        render_us < downgrade_us[level - 1] - 1500) {
        if (++p->stable_pairs == (level == 3 ? direct_recovery : 60u))
            next = level - 1;
    } else {
        p->stable_pairs = 0;
    }

    if (next != level) {
        *p = (lab_auto53){0};
        p->level = next;
    }
    return heights[next];
}

static inline unsigned lab_auto53_update(lab_auto53 *p, unsigned render_us, unsigned late)
{
    return lab_pressure_update(p,render_us,late,60);
}

#endif
