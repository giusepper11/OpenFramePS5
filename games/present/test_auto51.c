#include <assert.h>

#include "auto51.h"

static void test_pressure_and_recovery(void)
{
    lab_auto51 policy = {0};

    assert(lab_auto51_update(&policy, 28000, 60, 59) == 2160);
    assert(lab_auto51_update(&policy, 24499, 1, 60) == 2160);
    assert(lab_auto51_update(&policy, 24500, 0, 60) == 1440);
    assert(lab_auto51_update(&policy, 26000, 0, 60) == 1080);
    assert(lab_auto51_update(&policy, 28000, 0, 60) == 0);
    assert(lab_auto51_update(&policy, 26500, 0, 60) == 0);
    assert(lab_auto51_update(&policy, 26499, 0, 60) == 0);
    assert(lab_auto51_update(&policy, 26499, 2, 60) == 0);
    assert(lab_auto51_update(&policy, 26499, 0, 60) == 0);
    assert(lab_auto51_update(&policy, 26499, 1, 60) == 1080);
    assert(lab_auto51_update(&policy, 24500, 0, 60) == 1080);
    assert(lab_auto51_update(&policy, 24499, 0, 60) == 1080);
    assert(lab_auto51_update(&policy, 24499, 0, 60) == 1440);
    assert(lab_auto51_update(&policy, 23000, 0, 60) == 1440);
    assert(lab_auto51_update(&policy, 22999, 0, 60) == 1440);
    assert(lab_auto51_update(&policy, 22999, 0, 60) == 2160);
}

static void test_late_intervals(void)
{
    lab_auto51 clean_start = {0};
    lab_auto51 late_start = {0};
    lab_auto51 overloaded_start = {0};

    assert(lab_auto51_update(&clean_start, 20000, 0, 60) == 2160);
    assert(lab_auto51_update(&clean_start, 20000, 1, 60) == 2160);
    assert(lab_auto51_update(&clean_start, 20000, 2, 60) == 1440);
    assert(lab_auto51_update(&clean_start, 20000, 2, 60) == 1080);
    assert(lab_auto51_update(&clean_start, 20000, 2, 60) == 0);
    assert(lab_auto51_update(&late_start, 20000, 2, 60) == 1440);
    assert(lab_auto51_update(&overloaded_start, 28000, 1, 60) == 0);
}

int main(void)
{
    test_pressure_and_recovery();
    test_late_intervals();
    return 0;
}
