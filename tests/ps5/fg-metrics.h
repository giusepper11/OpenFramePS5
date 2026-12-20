#ifndef OPENFRAME_FG_METRICS_H
#define OPENFRAME_FG_METRICS_H
#include "probe.h"
#include "metrics.h"

/* All nine filtered histograms include a positive pseudocount per bin. */
static inline int check_histograms(probe_report *report, const float *bins)
{
    for (unsigned tile = 0; tile < 9; ++tile) {
        double sum = 0;
        for (unsigned i = 0; i < 256; ++i) {
            float p = bins[tile*256+i];
            if (!(p > 0 && p <= 1)) return 0;
            sum += p;
        }
        double error = sum > 1 ? sum-1 : 1-sum;
        if (error > report->normalization_max) report->normalization_max = error;
        if (error > 1e-6) return 0;
        ++report->histograms;
    }
    return 1;
}

static inline void compare_vectors(struct comparison *s, const uint32_t *a, const uint32_t *b, unsigned count)
{
    s->vectors += count;
    for (unsigned i = 0; i < count*2; i += 2)
        s->bad_vectors += a[i] != b[i] || a[i+1] != b[i+1];
}

static inline void compare_scene(struct comparison *s, const uint32_t *a, const uint32_t *b)
{
    s->bad_scores += a[0] != b[0];
    s->bad_history += a[1] != b[1];
    s->bad_counters += a[2] != b[2];
    float x, y;
    memcpy(&x, a, 4);
    memcpy(&y, b, 4);
    double delta = (double)x-y;
    if (delta < 0) delta = -delta;
    if (delta > s->score_max) s->score_max = delta;
}

/* kind 1 is FI float, 2 is FI RGB, other kinds are exact words.
 * Nonfinite data fails even if identical. Cap diagnostics for invalid values. */
static inline void compare_binding(struct pixel_error *e, const uint32_t *a, const uint32_t *b,
                                   unsigned pixels, unsigned channels, unsigned kind)
{
    *e = (struct pixel_error){0};
    for (unsigned i = 0; i < pixels; ++i) {
        int bad = 0;
        for (unsigned j = 0; j < channels; ++j) {
            if (kind == 2 && j == 3) continue;
            unsigned k = i*channels+j;
            double delta = a[k] != b[k];
            if (kind == 1 || kind == 2) {
                float x, y;
                memcpy(&x, a+k, 4);
                memcpy(&y, b+k, 4);
                delta = (double)x-y;
                if (delta < 0) delta = -delta;
                if (!(delta <= 131008)) delta = 131008;
            }
            e->sum += delta;
            if (delta > e->maximum) {
                e->maximum = delta;
                e->worst_component = k;
            }
            if (delta > 1e-5) {
                ++e->failed_components;
                bad = 1;
            }
        }
        e->failed_pixels += bad;
    }
}
#endif
