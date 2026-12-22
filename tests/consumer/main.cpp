#include <openframe/openframe.h>

static of_source_status acquire(void *, const of_completed_color *)
{
    return OF_SOURCE_OK; /* Synthetic, immutable host input. */
}

static void release(void *, const of_completed_color *) {}

int main()
{
    unsigned char color = 0;
    of_frame frame{OF_API_VERSION, 1280, 720, 42, &color, nullptr, nullptr};
    of_plan plan{};
    if (of_plan_frame(nullptr, &frame, &plan) != OF_OK ||
        plan.path != OF_PRESENT_REAL || plan.timestamp_us != frame.timestamp_us)
        return 1;
    of_frame_source *source = nullptr;
    of_source_config config{OF_SOURCE_VERSION, sizeof config, 1, nullptr, acquire, release};
    if (of_source_create(&config, &source) != OF_SOURCE_OK) return 1;
    return of_source_destroy(&source) == OF_SOURCE_OK && !source ? 0 : 1;
}
