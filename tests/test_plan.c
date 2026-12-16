#include <openframe/openframe.h>

#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

static const void *resource(unsigned int index)
{
    static unsigned char tokens[10];
    return &tokens[index];
}

static of_frame frame(uint32_t width, uint32_t height, uint64_t timestamp)
{
    of_frame value = { OF_API_VERSION, width, height, timestamp,
                       resource(1), NULL, NULL };
    return value;
}

static void test_startup_and_reset(void)
{
    of_frame current = frame(1920, 1080, 100);
    of_plan result = { OF_COLOR_ONLY, 0 };

    CHECK(of_plan_frame(NULL, &current, &result) == OF_OK);
    CHECK(result.path == OF_PRESENT_REAL);
    CHECK(result.timestamp_us == 100);

    result.path = OF_COLOR_DEPTH;
    result.timestamp_us = 7;
    CHECK(of_plan_frame(NULL, &current, &result) == OF_OK);
    CHECK(result.path == OF_PRESENT_REAL);
    CHECK(result.timestamp_us == 100);

    CHECK(of_plan_frame(&current, &current, &result) == OF_INVALID_ARGUMENT);
    CHECK(result.path == OF_PRESENT_REAL);
    CHECK(result.timestamp_us == 100);
}

static void test_resize_and_resource_intersection(void)
{
    of_frame previous = frame(1280, 720, 10);
    of_frame current = frame(1920, 1080, 5);
    of_plan result = { OF_COLOR_ONLY, 0 };

    previous.depth = resource(2);
    previous.motion_vectors = resource(3);
    current.depth = resource(4);
    current.motion_vectors = resource(5);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_PRESENT_REAL);
    CHECK(result.timestamp_us == 5);

    previous.width = current.width;
    previous.height = current.height;
    current.timestamp_us = 30;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_DEPTH_MOTION);
    CHECK(result.timestamp_us == 20);

    previous.motion_vectors = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_DEPTH);
    previous.motion_vectors = resource(3);
    current.motion_vectors = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_DEPTH);

    current.depth = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_ONLY);
    CHECK(result.timestamp_us == 20);

    current.depth = resource(4);
    previous.depth = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_ONLY);
}

static void test_motion_falls_back_to_color(void)
{
    of_frame previous = frame(640, 480, 100);
    of_frame current = frame(640, 480, 200);
    of_plan result = { OF_PRESENT_REAL, 0 };

    previous.motion_vectors = resource(3);
    current.motion_vectors = resource(4);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_COLOR_ONLY);
    CHECK(result.timestamp_us == 150);
}

static void test_midpoint_timing(void)
{
    of_frame previous = frame(800, 600, 10);
    of_frame current = frame(800, 600, 15);
    of_plan result = { OF_PRESENT_REAL, 0 };

    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.timestamp_us == 12);

    previous.timestamp_us = UINT64_MAX - 2;
    current.timestamp_us = UINT64_MAX;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.timestamp_us == UINT64_MAX - 1);

    previous.timestamp_us = 40;
    current.timestamp_us = 41;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_OK);
    CHECK(result.path == OF_PRESENT_REAL);
    CHECK(result.timestamp_us == 41);
}

static void test_invalid_frames_preserve_output(void)
{
    of_frame previous = frame(800, 600, 10);
    of_frame current = frame(800, 600, 20);
    of_plan result = { OF_COLOR_DEPTH_MOTION, 9876 };

    current.color = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    CHECK(result.path == OF_COLOR_DEPTH_MOTION);
    CHECK(result.timestamp_us == 9876);

    current = frame(0, 600, 20);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    current = frame(800, 0, 20);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);

    current = frame(800, 600, 20);
    current.api_version = OF_API_VERSION + 1;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_UNSUPPORTED_VERSION);
    CHECK(result.path == OF_COLOR_DEPTH_MOTION);
    CHECK(result.timestamp_us == 9876);

    current = frame(800, 600, 20);
    previous.api_version = 0;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_UNSUPPORTED_VERSION);
    previous.api_version = OF_API_VERSION;
    previous.color = NULL;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    previous = frame(0, 600, 10);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    previous = frame(800, 600, 21);
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    current.timestamp_us = previous.timestamp_us;
    CHECK(of_plan_frame(&previous, &current, &result) == OF_INVALID_ARGUMENT);
    CHECK(result.path == OF_COLOR_DEPTH_MOTION);
    CHECK(result.timestamp_us == 9876);
}

static void test_null_arguments(void)
{
    of_frame current = frame(320, 240, 1);
    of_plan result = { OF_COLOR_DEPTH, 55 };

    CHECK(of_plan_frame(NULL, NULL, &result) == OF_INVALID_ARGUMENT);
    CHECK(of_plan_frame(NULL, &current, NULL) == OF_INVALID_ARGUMENT);
    CHECK(of_plan_frame(&current, NULL, &result) == OF_INVALID_ARGUMENT);
    CHECK(result.path == OF_COLOR_DEPTH);
    CHECK(result.timestamp_us == 55);
}

int main(void)
{
    test_startup_and_reset();
    test_resize_and_resource_intersection();
    test_motion_falls_back_to_color();
    test_midpoint_timing();
    test_invalid_frames_preserve_output();
    test_null_arguments();

    if (failures != 0) {
        fprintf(stderr, "%d test check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    puts("All plan checks passed.");
    return EXIT_SUCCESS;
}
