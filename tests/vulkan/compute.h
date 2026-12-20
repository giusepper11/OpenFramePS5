#ifndef OPENFRAME_VULKAN_COMPUTE_H
#define OPENFRAME_VULKAN_COMPUTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GUARD_WORD UINT32_C(0xdeadbeef)

typedef enum { KERNEL_COPY, KERNEL_BLEND, KERNEL_SUBPIXEL, KERNEL_COUNT } Kernel;
typedef enum { DISPATCH_OK, DISPATCH_INVALID, DISPATCH_FAILED } DispatchResult;
typedef struct Compute Compute;

typedef struct {
    uint32_t width, height, stride_a, stride_b, stride_out;
    int32_t dx, dy;
} Dispatch;

typedef struct {
    const uint32_t *a, *b;
    uint32_t *rgb, *mask;
    size_t words_a, words_b, words_out;
} Pixels;

enum { BLOCK_WORDS = 7, CANDIDATE_WORDS = 2, SUMMARY_WORDS = 8 };

typedef struct {
    const uint32_t *a, *b;
    uint32_t *blocks, *candidates, *summary;
    size_t words_a, words_b, words_blocks, words_candidates, words_summary;
} MotionBuffers;

Compute *compute_create(size_t capacity, const char *const shaders[KERNEL_COUNT],
                        bool software, bool validate, bool motion);
bool compute_destroy(Compute *compute);
DispatchResult compute_dispatch(Compute *compute, Kernel kernel,
                                const Dispatch *dispatch, const Pixels *pixels);
DispatchResult compute_motion(Compute *compute, const Dispatch *dispatch, const MotionBuffers *buffers);

#endif
