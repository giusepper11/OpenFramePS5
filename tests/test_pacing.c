#include <openframe/pacing.h>
#include <limits.h>
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (0)

int main(void)
{
    of_pacing a = {0}, b;
    CHECK(!of_pacing_source(&a, 1, 1));
    CHECK(!of_pacing_reset(NULL, OF_PACING_ADAPTIVE));
    CHECK(of_pacing_reset(&a, OF_PACING_ADAPTIVE));
    CHECK(of_pacing_reset(&b, OF_PACING_FIXED));
    CHECK(!of_pacing_source(&a, 0, 1));
    CHECK(!of_pacing_source(&a, 2, 1));
    CHECK(of_pacing_source(&a, 1, 24000) == OF_PACING_X2);
    CHECK(!of_pacing_reset(&a, (of_pacing_mode)99));
    CHECK(!of_pacing_source(&a, 2, 24000));
    CHECK(!of_pacing_midpoint(&a, 2, 1, 0, 0));
    CHECK(of_pacing_midpoint(&a, 1, UINT_MAX, 0, 0) == 7000);
    CHECK(!of_pacing_midpoint(&a, 1, 1, 0, 0));
    CHECK(of_pacing_source(&a, 2, UINT_MAX) == OF_PACING_DIRECT);
    CHECK(!of_pacing_midpoint(&a, 2, 1, 0, 0));
    for (unsigned i = 3; i <= 15; ++i) {
        CHECK(of_pacing_source(&a, i, i == 4 ? 18001 : 18000) == OF_PACING_DIRECT);
    }
    CHECK(of_pacing_source(&a, 16, 18000) == OF_PACING_X2);
    CHECK(of_pacing_midpoint(&a, 16, 7100, 33366, 16683) == 7500);
    CHECK(of_pacing_source(&a, 17, 1) == OF_PACING_X2);
    CHECK(of_pacing_reset(&a, OF_PACING_ADAPTIVE));
    for (unsigned i = 1; i <= 5400; ++i) {
        unsigned tick = i % 300;
        unsigned us = tick >= 61 && tick <= 180 ? 26000 : 3000;
        of_pacing_action action = of_pacing_source(&a, i, us);
        CHECK(of_pacing_source(&b, i, us) == OF_PACING_X2);
        CHECK(of_pacing_midpoint(&b, i, 7100, 16683, 16683) == 7500);
        if (tick >= 62 && tick < 192) {
            CHECK(action == OF_PACING_DIRECT);
        } else {
            CHECK(action == OF_PACING_X2);
            unsigned delay = of_pacing_midpoint(&a, i, 7100, 16683, 16683);
            CHECK(delay >= 7000 && delay <= 16000);
            if (tick == 192) CHECK(delay == 7500);
        }
    }
    CHECK(a.recovery.entries == 18 && a.recovery.returns == 18);
    return 0;
}
