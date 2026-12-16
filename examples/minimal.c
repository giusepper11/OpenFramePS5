#include <openframe/openframe.h>

#include <stdio.h>

int main(void)
{
    /* Synthetic addresses stand in for borrowed renderer resources. */
    unsigned char color_a = 0, color_b = 0;
    of_frame frame_a = { OF_API_VERSION, 1920u, 1080u, 1000000u,
                         &color_a, NULL, NULL };
    of_frame frame_b = { OF_API_VERSION, 1920u, 1080u, 1033333u,
                         &color_b, NULL, NULL };
    of_plan plan;
    of_result result;

    result = of_plan_frame(NULL, &frame_a, &plan);
    if (result != OF_OK) {
        return 1;
    }
    printf("first frame: path=%d time=%llu us\n", (int)plan.path,
           (unsigned long long)plan.timestamp_us);

    result = of_plan_frame(&frame_a, &frame_b, &plan);
    if (result != OF_OK) {
        return 1;
    }
    printf("candidate: path=%d time=%llu us\n", (int)plan.path,
           (unsigned long long)plan.timestamp_us);

    /* Explicit reset: NULL previous starts a new sequence. */
    result = of_plan_frame(NULL, &frame_b, &plan);
    if (result != OF_OK) {
        return 1;
    }
    printf("after reset: path=%d time=%llu us\n", (int)plan.path,
           (unsigned long long)plan.timestamp_us);
    return 0;
}
