#include "hybrid.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOCAL = METHOD_COUNT, ADAPTIVE, ROBUST, HYBRID };
static const char *const methods[] = {
    "repeat", "blend", "motion", "local", "adaptive", "robust", "hybrid"
};
enum { DIAGNOSTICS = ROBUST_DECISIONS + CONFIDENCE_COUNT, HYBRID_COLUMNS = DIAGNOSTICS + SOURCE_COUNT };

static const struct {
    const char *prefix;
    int method_count, scene_count, columns;
} protocols[] = {
    [1] = { "", METHOD_COUNT, CUT + 1, 0 },
    [2] = { "v2_", LOCAL + 1, OCCLUDER + 1, DECISION_COUNT },
    [3] = { "v3_", ADAPTIVE + 1, OCCLUDER + 1, DECISION_COUNT },
    [4] = { "v4_", ROBUST + 1, PARALLAX + 1, DIAGNOSTICS },
    [5] = { "v5_", HYBRID + 1, SCENE_COUNT, HYBRID_COLUMNS }
};

typedef struct {
    int version;
    const char *dir;
} Options;

typedef struct {
    Workspace work;
    HybridMaps maps;
    MotionHistory history;
} LocalState;

typedef struct {
    const char *name;
    Region area;
} NamedRegion;

static int select_regions(int version, Scene scene, int target, NamedRegion regions[5])
{
    regions[0] = (NamedRegion){ "full", full };
    regions[1] = (NamedRegion){ "interior", interior };
    if (scene == HUD) {
        regions[2] = (NamedRegion){ "hud", overlay };
        regions[3] = (NamedRegion){ "ring", ring };
        return version == 1 ? 3 : 4;
    }
    if (scene == SPLIT) {
        regions[2] = (NamedRegion){ "upper", upper };
        regions[3] = (NamedRegion){ "lower", lower };
        return 4;
    }
    if (scene == OCCLUDER) {
        Region areas[3];
        occluder_regions(target, areas);
        regions[2] = (NamedRegion){ "foreground", areas[0] };
        regions[3] = (NamedRegion){ "visible_a", areas[1] };
        regions[4] = (NamedRegion){ "visible_b", areas[2] };
        return 5;
    }
    return 2;
}

static bool dump(Options options, Scene scene, int target, const char *role,
                 const Image *image, const Image *reference)
{
    if (!options.dir)
        return true;
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/%s%s_%d_%s%s.ppm", options.dir,
                     protocols[options.version].prefix, scene_names[scene], target,
                     role, reference ? "_error" : "");
    if (n < 0 || (size_t)n >= sizeof(path)) {
        fputs("Invalid dump path or path too long\n", stderr);
        return false;
    }

    FILE *file = fopen(path, "wb");
    if (!file) {
        fprintf(stderr, "Cannot open dump file %s\n", path);
        return false;
    }
    bool ok = fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT) > 0;
    for (int y = 0; ok && y < HEIGHT; ++y) {
        uint8_t row[WIDTH][CHANNELS];
        memcpy(row, image->rgb[y], sizeof(row));
        if (reference) {
            for (int x = 0; x < WIDTH; ++x)
                for (int c = 0; c < CHANNELS; ++c)
                    row[x][c] = (uint8_t)abs(row[x][c] - reference->rgb[y][x][c]);
        }
        ok = fwrite(row, 1, sizeof(row), file) == sizeof(row);
    }
    if (fclose(file) != 0 || !ok) {
        fprintf(stderr, "Cannot write dump file %s\n", path);
        return false;
    }
    return true;
}

static bool diagnostic_map(Options options, Scene scene, int target, const char *role,
                           const uint8_t *labels, const uint8_t colors[][CHANNELS],
                           unsigned classes, unsigned *counts)
{
    Image map;
    for (int i = 0; i < WIDTH * HEIGHT; ++i) {
        unsigned d = labels[i];
        if (d >= classes)
            return false;
        ++counts[d];
        if (options.dir)
            memcpy(map.rgb[i / WIDTH][i % WIDTH], colors[d], CHANNELS);
    }
    return dump(options, scene, target, role, &map, NULL);
}

static bool run_predictor(int method, const Image *a, const Image *b, Image *out,
                          LocalState *state)
{
    switch (method) {
    case LOCAL:
        return predict_local(a, b, out, state->maps.decisions, &state->work);
    case ADAPTIVE:
        return predict_adaptive(a, b, out, state->maps.decisions, &state->work);
    case ROBUST:
        return predict_robust(a, b, out, state->maps.decisions, state->maps.confidence, &state->work);
    case HYBRID:
        return predict_hybrid(a, b, out, &state->maps, &state->history, USE_HISTORY);
    default:
        predict((Method)method, a, b, out);
        return true;
    }
}

static bool diagnostics(Options options, Scene scene, int target, int method,
                        const LocalState *state, unsigned *counts)
{
    static const char *const roles[] = {
        [LOCAL] = "local_decision", [ADAPTIVE] = "adaptive_decision",
        [ROBUST] = "robust_decision", [HYBRID] = "hybrid_decision"
    };
    static const uint8_t decisions[ROBUST_DECISIONS][CHANNELS] = {
        { 255, 255, 255 }, { 0, 255, 0 }, { 255, 0, 0 }, { 0, 0, 255 }, { 255, 0, 255 },
        { 0, 255, 255 }, { 255, 255, 0 }
    };
    static const uint8_t confidence[CONFIDENCE_COUNT][CHANNELS] = {
        { 0, 255, 0 }, { 255, 128, 0 }, { 128, 0, 255 }
    };
    static const uint8_t sources[SOURCE_COUNT][CHANNELS] = {
        { 64, 64, 64 }, { 0, 255, 255 }, { 255, 0, 0 }, { 0, 0, 255 },
        { 255, 128, 0 }, { 128, 0, 255 }
    };
    if (method < LOCAL)
        return true;
    unsigned classes = method >= ROBUST ? ROBUST_DECISIONS : DECISION_COUNT;
    if (!diagnostic_map(options, scene, target, roles[method], state->maps.decisions,
                        decisions, classes, counts))
        return false;
    const char *role = method == HYBRID ? "hybrid_confidence" : "robust_confidence";
    if (method >= ROBUST && !diagnostic_map(options, scene, target, role, state->maps.confidence,
                                            confidence, CONFIDENCE_COUNT, counts + ROBUST_DECISIONS))
        return false;
    return method != HYBRID ||
           diagnostic_map(options, scene, target, "hybrid_source", state->maps.source,
                          sources, SOURCE_COUNT, counts + DIAGNOSTICS);
}

static bool finish_row(int version, int populated, const unsigned *counts)
{
    for (int i = 0; i < protocols[version].columns; ++i) {
        if (putchar(',') == EOF || (i < populated && printf("%u", counts[i]) < 0))
            return false;
    }
    return putchar('\n') != EOF;
}

static bool evaluate(Scene scene, int target, Options options, LocalState *state)
{
    Image a, b, reference, prediction;
    of_plan plan;
    render(scene, target - 1, &a);
    render(scene, target + 1, &b);
    render(scene, target, &reference);
    bool reset = pair_crosses_cut(scene, target);
    if (!plan_pair(reset ? NULL : &a, &b, &plan))
        return false;

    char prefix[160];
    int n = snprintf(prefix, sizeof(prefix),
                     "%d,synthetic-host,%s,%d,%d,%d,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64,
                     options.version, scene_names[scene], target - 1, target + 1, target,
                     a.time_us, b.time_us, reference.time_us, plan.timestamp_us);
    if (n < 0 || (size_t)n >= sizeof(prefix))
        return false;
    if (reset) {
        state->history = (MotionHistory){ 0 };
        return printf("%s,reset-cut,,,,,,", prefix) >= 0 && finish_row(options.version, 0, NULL);
    }

    if (!dump(options, scene, target, "a", &a, NULL) ||
        !dump(options, scene, target, "b", &b, NULL) ||
        !dump(options, scene, target, "reference", &reference, NULL))
        return false;

    NamedRegion regions[5];
    int region_count = select_regions(options.version, scene, target, regions);
    int method_count = protocols[options.version].method_count;
    for (int m = 0; m < method_count; ++m) {
        memset(&prediction, 0, sizeof(prediction));
        unsigned counts[HYBRID_COLUMNS] = { 0 };
        if (!run_predictor(m, &a, &b, &prediction, state) ||
            !diagnostics(options, scene, target, m, state, counts) ||
            prediction.time_us != plan.timestamp_us ||
            !dump(options, scene, target, methods[m], &prediction, NULL) ||
            !dump(options, scene, target, methods[m], &prediction, &reference))
            return false;
        for (int r = 0; r < region_count; ++r) {
            Score result;
            if (!score(&prediction, &reference, regions[r].area, &result))
                return false;
            if (printf("%s,scored,%s,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u",
                       prefix, methods[m], regions[r].name, result.samples, result.sae,
                       result.sse, result.max_abs) < 0)
                return false;
            int populated = m == HYBRID ? HYBRID_COLUMNS : m == ROBUST ? DIAGNOSTICS : DECISION_COUNT;
            if (!finish_row(options.version, m >= LOCAL && r == 0 ? populated : 0, counts))
                return false;
        }
    }
    return true;
}

int main(int argc, char **argv)
{
    Options options = { 0, NULL };
    for (int i = 1; i < argc; i += 2) {
        const char *value = argv[i + 1];
        if (value && !options.version && strcmp(argv[i], "--protocol") == 0 &&
            value[0] >= '1' && value[0] <= '5' && value[1] == '\0') {
            options.version = value[0] - '0';
        } else if (value && *value && !options.dir && strcmp(argv[i], "--dump") == 0) {
            options.dir = value;
        } else {
            fputs("Usage: openframe_quality_lab [--protocol 1|2|3|4|5] [--dump DIR]\n", stderr);
            return EXIT_FAILURE;
        }
    }
    if (!options.version)
        options.version = 1;
    LocalState state;
    printf("version,origin,scene,a,b,target,a_us,b_us,target_us,plan_us,"
           "outcome,method,region,samples,sae,sse,max_abs%s%s%s\n",
           options.version >= 2 ? ",stationary,matched,a_only,b_only,fallback" : "",
           options.version >= 4 ? ",resampled,blended,strong,weak,ambiguous" : "",
           options.version == 5 ? ",kept,global_pair,border_a,border_b,rechecked,temporal" : "");
    int scene_count = protocols[options.version].scene_count;
    for (int s = 0; s < scene_count; ++s) {
        state.history = (MotionHistory){ 0 };
        Image first;
        of_plan startup;
        render((Scene)s, 0, &first);
        if (!plan_pair(NULL, &first, &startup)) {
            fprintf(stderr, "Unexpected startup plan for %s\n", scene_names[s]);
            return EXIT_FAILURE;
        }
        for (int i = 1; i < LAST_FRAME; i += 2) {
            if (!evaluate((Scene)s, i, options, &state)) {
                fprintf(stderr, "Evaluation failed for %s target %d\n", scene_names[s], i);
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
