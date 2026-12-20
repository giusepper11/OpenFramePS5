#include "motion_quality.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool panel(const char *dir, bool confidence, Scene scene, int target, const Image *reference,
                  const MotionPrediction predictions[MQ_COUNT])
{
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/%s_%s_%d.ppm", dir,
                     confidence ? "confidence" : "motion", scene_names[scene], target);
    if (n < 0 || (size_t)n >= sizeof(path)) {
        fputs("Invalid panel path or path too long\n", stderr);
        return false;
    }
    FILE *file = fopen(path, "wb");
    if (!file) {
        fprintf(stderr, "Cannot open panel %s\n", path);
        return false;
    }
    bool ok = fprintf(file, "P6\n%d %d\n255\n", WIDTH * (1 + MQ_COUNT), HEIGHT * 2) > 0;
    for (int y = 0; ok && y < HEIGHT * 2; ++y) {
        uint8_t row[1 + MQ_COUNT][WIDTH][CHANNELS] = { 0 };
        if (y < HEIGHT)
            memcpy(row[0], reference->rgb[y], sizeof(row[0]));
        for (int m = 0; m < MQ_COUNT; ++m) {
            const Image *image = &predictions[m].image;
            if (y < HEIGHT) {
                memcpy(row[m + 1], image->rgb[y], sizeof(row[0]));
            } else {
                int j = y - HEIGHT;
                for (int x = 0; x < WIDTH; ++x)
                    for (int c = 0; c < CHANNELS; ++c)
                        row[m + 1][x][c] = (uint8_t)abs(image->rgb[j][x][c] - reference->rgb[j][x][c]);
            }
        }
        ok = fwrite(row, 1, sizeof(row), file) == sizeof(row);
    }
    if (fclose(file) != 0 || !ok) {
        fprintf(stderr, "Cannot write panel %s\n", path);
        return false;
    }
    return true;
}

static bool report(const char *prefix, const Image *reference, const MotionPrediction *prediction,
                   const char *method, const char *name, Region area, bool diagnostics,
                   const char *policy)
{
    Score s;
    if (!score(&prediction->image, reference, area, &s))
        return false;
    if (printf("%s,scored,%s,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u",
               prefix, method, name, s.samples, s.sae, s.sse, s.max_abs) < 0)
        return false;
    if (!diagnostics)
        return printf(",,,,,,%s\n", policy) >= 0;
    const unsigned *counts = prediction->counts;
    return printf(",%u,%u,%u,%u,%u,%u%s\n", counts[STATIONARY], counts[MATCHED],
                  counts[A_ONLY], counts[B_ONLY], counts[FALLBACK], prediction->global_rescues,
                  policy) >= 0;
}

static bool evaluate(Scene scene, int target, const char *dir, bool confidence)
{
    static const char *const methods[] = { "full", "half", "hierarchical", "corrected" };
    const char *blank = confidence ? ",,," : "";
    Image a, b, reference;
    of_plan plan;
    render(scene, target - 1, &a);
    render(scene, target + 1, &b);
    render(scene, target, &reference);
    bool reset = pair_crosses_cut(scene, target);
    if (!plan_pair(reset ? NULL : &a, &b, &plan))
        return false;
    char prefix[160];
    int n = snprintf(prefix, sizeof(prefix), "synthetic,%s,%d,%d,%d,%" PRIu64 ",%" PRIu64
                     ",%" PRIu64 ",%" PRIu64, scene_names[scene], target - 1, target + 1,
                     target, a.time_us, b.time_us, plan.timestamp_us, reference.time_us);
    if (n < 0 || (size_t)n >= sizeof(prefix))
        return false;
    if (reset)
        return printf("%s,reset,,,,,,,,,,,,%s\n", prefix, blank) >= 0;

    MotionPrediction predictions[MQ_COUNT];
    char actions[48];
    if (confidence) {
        ConfidenceReport policy;
        if (!compare_confidence(&a, &b, (ConfidencePolicy){16, true, true}, predictions, &policy))
            return false;
        snprintf(actions, sizeof(actions), ",%u,%u,%u", policy.counts[MQ_REJECTED],
                 policy.counts[MQ_INHERITED], policy.counts[MQ_UNCHANGED]);
    } else if (!compare_motion(&a, &b, predictions))
        return false;
    const char *names[5] = { "full", "interior" };
    Region areas[5] = { full, interior };
    if (scene == HUD) {
        names[2] = "hud"; names[3] = "ring";
        areas[2] = overlay; areas[3] = ring;
    } else if (scene == SPLIT) {
        names[2] = "upper"; names[3] = "lower";
        areas[2] = upper; areas[3] = lower;
    } else if (scene == OCCLUDER) {
        names[2] = "foreground"; names[3] = "visible_a"; names[4] = "visible_b";
        occluder_regions(target, &areas[2]);
    }
    for (int m = 0; m < MQ_COUNT; ++m) {
        if (predictions[m].image.time_us != plan.timestamp_us)
            return false;
        for (int r = 0; r < 5 && names[r]; ++r)
            if (!report(prefix, &reference, &predictions[m], methods[m + confidence],
                        names[r], areas[r], r == 0,
                        confidence && m == MQ_COUNT - 1 && r == 0 ? actions : blank))
                return false;
    }
    return !dir || panel(dir, confidence, scene, target, &reference, predictions);
}

int main(int argc, char **argv)
{
    const char *dir = NULL;
    bool confidence = argc > 1 && strcmp(argv[1], "--confidence") == 0;
    int arg = confidence ? 2 : 1;
    if (argc == arg + 2 && strcmp(argv[arg], "--dump") == 0 && *argv[arg + 1])
        dir = argv[arg + 1];
    else if (argc != arg) {
        fputs("Usage: openframe_motion_quality [--confidence] [--dump DIR]\n", stderr);
        return EXIT_FAILURE;
    }
    printf("kind,scene,a,b,target,a_us,b_us,mid_us,target_us,outcome,method,region,samples,"
           "sae,sse,max_abs,stationary,bilateral,a_only,b_only,fallback,global_rescues%s\n",
           confidence ? ",rejected,inherited,unchanged" : "");
    for (int scene = 0; scene < SCENE_COUNT; ++scene) {
        for (int i = 1; i < LAST_FRAME; i += 2) {
            if (!evaluate((Scene)scene, i, dir, confidence)) {
                fprintf(stderr, "Evaluation failed for %s target %d\n", scene_names[scene], i);
                return EXIT_FAILURE;
            }
        }
    }
    if (fflush(stdout) != 0 || ferror(stdout)) {
        fputs("Failed to write CSV\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
