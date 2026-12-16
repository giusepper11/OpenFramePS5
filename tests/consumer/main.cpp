#include <openframe/openframe.h>

int main()
{
    unsigned char color = 0;
    of_frame frame{OF_API_VERSION, 1280, 720, 42, &color, nullptr, nullptr};
    of_plan plan{};
    return of_plan_frame(nullptr, &frame, &plan) == OF_OK &&
           plan.path == OF_PRESENT_REAL && plan.timestamp_us == frame.timestamp_us
               ? 0 : 1;
}
