#ifndef OPENFRAME_METRICS_H
#define OPENFRAME_METRICS_H
#include <stdint.h>
#include <string.h>

/* Frozen FP32 policy. All RGBA components participate, including alpha. */
struct pixel_error {
    double sum, maximum;
    uint32_t worst_component, failed_pixels, failed_components;
};

static inline int compare_rgba(struct pixel_error *e, const float *actual,
                        const uint32_t *reference, uint32_t pixels)
{
    *e = (struct pixel_error){0};
    for (uint32_t i = 0; i < pixels; ++i) {
        int failed = 0;
        for (uint32_t channel = 0; channel < 4; ++channel) {
            uint32_t k = 4*i + channel;
            float expected;
            memcpy(&expected, reference + k, sizeof expected);
            double delta = (double)actual[k] - expected;
            if (delta < 0) delta = -delta;
            if (!(delta <= 131008.0)) return 0;
            e->sum += delta;
            if (delta > e->maximum) {
                e->maximum = delta;
                e->worst_component = k;
            }
            if (delta > 1e-5) {
                ++e->failed_components;
                failed = 1;
            }
        }
        e->failed_pixels += failed;
    }
    return 1;
}
#endif
