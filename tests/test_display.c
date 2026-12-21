#include <openframe/display.h>
#include <limits.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Failed: %s\n",#x); return 1; } } while (0)
int main(void)
{
    const unsigned widths[] = {1280, 1600, 1920};
    for (unsigned i = 0; i < 3; ++i) {
        unsigned width = widths[i], height = width * 9 / 16;
        CHECK(of_display_supported(width, height, 30));
        CHECK(of_display_supported(width, height, 60));
        CHECK(!of_display_supported(width, height, 120));
        CHECK(!of_display_supported(width, height + 1, 60));
    }
    CHECK(!of_display_supported(3840, 2160, 60));
    CHECK(!of_display_flow(42, 4000, 7000, 13500));
    CHECK(!of_display_flow(33, 0, 7000, 13500));
    CHECK(!of_display_flow(33, 4000, 0, 13500));
    CHECK(!of_display_flow(33, 4000, 7000, 2000));
    CHECK(of_display_flow(33, 4500, 7000, 13500) == 50);
    CHECK(of_display_flow(33, 4501, 7000, 13500) == 33);
    CHECK(of_display_flow(33, 6499, 7000, 13500) == 33);
    CHECK(of_display_flow(33, 6500, 7000, 13500) == 25);
    CHECK(of_display_flow(50, UINT_MAX, UINT_MAX, 13500) == 33);
    unsigned flow = 33;
    const unsigned expected[] = {50, 33, 25, 25, 33, 50, 50};
    for (unsigned i = 0; i < 7; ++i) {
        flow = of_display_flow(flow, i >= 1 && i <= 3 ? 8000 : 3000, 7200, 13500);
        CHECK(flow == expected[i]);
    }
    return 0;
}
