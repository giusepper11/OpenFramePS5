#include <assert.h>

#include "auto54.h"

static void test_pressure(void)
{
    static const unsigned cutoffs[] = {24500, 26000, 28000};
    static const unsigned heights[] = {2160, 1440, 1080, 0};
    lab_auto54 policy = {0};
    unsigned rung;

    for (rung = 0; rung < 3; ++rung) {
        assert(lab_auto54_update(&policy, cutoffs[rung], 0) == heights[rung]);
        assert(lab_auto54_update(&policy, cutoffs[rung] - 1, 0) == heights[rung]);
        assert(lab_auto54_update(&policy, cutoffs[rung], 0) == heights[rung]);
        assert(lab_auto54_update(&policy, cutoffs[rung], 0) == heights[rung + 1]);
    }

    policy = (lab_auto54){0};
    assert(lab_auto54_update(&policy, 32000, 0) == 2160);
    assert(lab_auto54_update(&policy, 32000, 0) == 2160);
    assert(lab_auto54_update(&policy, 32000, 0) == 0);
}

static void test_lateness(void)
{
    static const unsigned heights[] = {2160, 1440, 1080, 0};
    lab_auto54 policy = {0};
    unsigned rung;
    unsigned pair;

    for (rung = 0; rung < 3; ++rung) {
        for (pair = 0; pair < 4; ++pair)
            assert(lab_auto54_update(&policy, 20000, 1) == heights[rung]);
        for (pair = 0; pair < 8; ++pair)
            assert(lab_auto54_update(&policy, 20000, 0) == heights[rung]);
        for (pair = 0; pair < 3; ++pair) {
            assert(lab_auto54_update(&policy, 20000, 1) == heights[rung]);
            assert(lab_auto54_update(&policy, 20000, 0) == heights[rung]);
        }
        assert(lab_auto54_update(&policy, 20000, 1) == heights[rung + 1]);
    }
}

static void test_recovery(void)
{
    static const unsigned cutoffs[] = {23000, 24500, 26500};
    static const unsigned heights[] = {2160, 1440, 1080, 0};
    lab_auto54 policy = {0};
    unsigned level;
    unsigned pair;

    for (pair = 0; pair < 3; ++pair)
        lab_auto54_update(&policy, 28000, 0);

    for (level = 3; level; --level) {
        unsigned cutoff = cutoffs[level - 1];
        for (pair = 0; pair < (level == 3 ? 89u : 59u); ++pair)
            assert(lab_auto54_update(&policy, cutoff - 1, 0) == heights[level]);
        assert(lab_auto54_update(&policy, cutoff, 0) == heights[level]);
        for (pair = 0; pair < (level == 3 ? 89u : 59u); ++pair)
            assert(lab_auto54_update(&policy, cutoff - 1, 0) == heights[level]);
        assert(lab_auto54_update(&policy, cutoff - 1, 1) == heights[level]);
        for (pair = 0; pair < (level == 3 ? 89u : 59u); ++pair)
            assert(lab_auto54_update(&policy, cutoff - 1, 0) == heights[level]);
        assert(lab_auto54_update(&policy, cutoff - 1, 0) == heights[level - 1]);
    }
}

int main(void)
{
    test_pressure();
    test_lateness();
    test_recovery();
    return 0;
}
