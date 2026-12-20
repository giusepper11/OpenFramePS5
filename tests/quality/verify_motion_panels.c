#include "motion_quality.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "Panel verification failed at line %d: %s\n", __LINE__, #test); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

/* Check the stream in tile order, independently of the writer's row layout. */
static void check_panel(bool confidence, Scene scene, int target, const Image *reference,
                        const MotionPrediction predictions[MQ_COUNT])
{
    char name[128];
    snprintf(name, sizeof(name), "%s_%s_%d.ppm", confidence ? "confidence" : "motion",
             scene_names[scene], target);
    FILE *file = fopen(name, "rb");
    CHECK(file);
    const char header[] = "P6\n256 96\n255\n";
    for (size_t i = 0; i < sizeof(header) - 1; ++i)
        CHECK(fgetc(file) == header[i]);
    for (int half = 0; half < 2; ++half)
        for (int y = 0; y < HEIGHT; ++y)
            for (int tile = 0; tile <= MQ_COUNT; ++tile) {
                const Image *image = tile ? &predictions[tile - 1].image : reference;
                for (int x = 0; x < WIDTH; ++x)
                    for (int c = 0; c < CHANNELS; ++c) {
                        int value = image->rgb[y][x][c];
                        if (half)
                            value = abs(value - reference->rgb[y][x][c]);
                        CHECK(fgetc(file) == value);
                    }
            }
    CHECK(fgetc(file) == EOF && !ferror(file));
    CHECK(fclose(file) == 0);
}

static void check_line(FILE *csv, const char *prefix, const char *suffix)
{
    char line[512];
    CHECK(fgets(line, sizeof(line), csv));
    line[strcspn(line, "\r\n")] = 0;
    if (strncmp(line, prefix, strlen(prefix)) || strcmp(line + strlen(prefix), suffix)) {
        fprintf(stderr, "Expected %s%s\nReceived %s\n", prefix, suffix, line);
        exit(EXIT_FAILURE);
    }
}

/* Count usable global footprints independently of the reported decisions. */
static unsigned rescues(const Image *a, const Image *b, GlobalEstimate global,
                        const MotionPrediction *prediction)
{
    unsigned total = 0;
    if (!global.reliable)
        return 0;
    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x) {
            if (prediction->blocks[y/BLOCK][x/BLOCK].confidence == STRONG ||
                !memcmp(a->rgb[y][x], b->rgb[y][x], CHANNELS))
                continue;
            for (int sign = -1; sign <= 1; sign += 2) {
                int u = 2*x + sign * global.d.x, v = 2*y + sign * global.d.y;
                if (u >= 0 && u <= 2*(WIDTH-1) && v >= 0 && v <= 2*(HEIGHT-1)) {
                    ++total;
                    break;
                }
            }
        }
    return total;
}

static int check_scores(FILE *csv, Scene scene, int target, const char *prefix,
                        const Image *reference, const MotionPrediction *prediction, int method,
                        const ConfidenceReport *policy)
{
    static const char *const methods[] = { "full", "half", "hierarchical", "corrected" };
    static const char *const names[] = {
        "full", "interior", "hud", "ring", "upper", "lower", "foreground", "visible_a", "visible_b"
    };
    Region areas[9] = { full, interior, overlay, ring, upper, lower };
    if (scene == OCCLUDER)
        occluder_regions(target, &areas[6]);
    unsigned counts[DECISION_COUNT] = { 0 };
    for (int i = 0; i < WIDTH * HEIGHT; ++i) {
        CHECK(prediction->decisions[i] < DECISION_COUNT);
        ++counts[prediction->decisions[i]];
    }
    CHECK(counts[STATIONARY] + counts[MATCHED] + counts[A_ONLY] +
          counts[B_ONLY] + counts[FALLBACK] == 3072);
    int rows = 0;
    for (int r = 0; r < 9; ++r) {
        if (r >= 2 && scene != (r < 4 ? HUD : r < 6 ? SPLIT : OCCLUDER))
            continue;
        Score s;
        CHECK(score(&prediction->image, reference, areas[r], &s));
        char details[128] = ",,,,,,";
        if (r == 0)
            snprintf(details, sizeof(details), ",%u,%u,%u,%u,%u,%u", counts[STATIONARY],
                     counts[MATCHED], counts[A_ONLY], counts[B_ONLY], counts[FALLBACK],
                     prediction->global_rescues);
        char actions[48] = "";
        if (policy) {
            strcpy(actions, ",,,");
            if (method == 2 && r == 0) {
                unsigned totals[MQ_ACTIONS] = {0};
                for (int y = 0; y < BLOCKS_Y; ++y)
                    for (int x = 0; x < BLOCKS_X; ++x) {
                        CHECK((unsigned)policy->actions[y][x] < MQ_ACTIONS);
                        ++totals[policy->actions[y][x]];
                    }
                CHECK(totals[MQ_REJECTED] + totals[MQ_INHERITED] + totals[MQ_UNCHANGED] == 48);
                snprintf(actions, sizeof(actions), ",%u,%u,%u", totals[MQ_REJECTED],
                         totals[MQ_INHERITED], totals[MQ_UNCHANGED]);
            }
        }
        char suffix[256];
        snprintf(suffix, sizeof(suffix), "scored,%s,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u%s%s",
                 methods[method + (policy != NULL)], names[r], s.samples, s.sae, s.sse, s.max_abs,
                 details, actions);
        check_line(csv, prefix, suffix);
        ++rows;
    }
    return rows;
}

static void verify(bool confidence)
{
    FILE *csv = fopen(confidence ? "confidence.csv" : "report.csv", "r");
    CHECK(csv);
    check_line(csv, "kind,scene,a,b,target,a_us,b_us,mid_us,target_us,outcome,method,region,"
               "samples,sae,sse,max_abs,stationary,bilateral,a_only,b_only,fallback,global_rescues",
               confidence ? ",rejected,inherited,unchanged" : "");
    int scored = 0, predictions = 0, resets = 0;
    for (int scene = 0; scene < SCENE_COUNT; ++scene) {
        for (int target = 1; target < LAST_FRAME; target += 2) {
            Image a, b, reference;
            render((Scene)scene, target - 1, &a);
            render((Scene)scene, target + 1, &b);
            render((Scene)scene, target, &reference);
            bool cut = scene == CUT && target == 3;
            uint64_t mid = cut ? b.time_us : a.time_us + (b.time_us - a.time_us) / 2;
            char prefix[160];
            snprintf(prefix, sizeof(prefix), "synthetic,%s,%d,%d,%d,%" PRIu64 ",%" PRIu64
                     ",%" PRIu64 ",%" PRIu64 ",", scene_names[scene], target - 1, target + 1,
                     target, a.time_us, b.time_us, mid, reference.time_us);
            if (cut) {
                check_line(csv, prefix, confidence ? "reset,,,,,,,,,,,,,,," : "reset,,,,,,,,,,,,");
                ++resets;
                continue;
            }
            MotionPrediction out[MQ_COUNT];
            ConfidenceReport policy;
            if (confidence)
                CHECK(compare_confidence(&a, &b, (ConfidencePolicy){16, true, true}, out, &policy));
            else
                CHECK(compare_motion(&a, &b, out));
            check_panel(confidence, (Scene)scene, target, &reference, out);
            GlobalEstimate global = estimate_global(&a, &b, true, NULL);
            for (int m = 0; m < MQ_COUNT; ++m) {
                CHECK(out[m].global_rescues == rescues(&a, &b, global, &out[m]));
                scored += check_scores(csv, (Scene)scene, target, prefix, &reference, &out[m], m,
                                       confidence ? &policy : NULL);
                ++predictions;
            }
        }
    }
    CHECK(scored == 363 && predictions == 150 && resets == 1);
    CHECK(fgetc(csv) == EOF && !ferror(csv));
    CHECK(fclose(csv) == 0);
}

int main(void)
{
    verify(false);
    verify(true);
    return EXIT_SUCCESS;
}
