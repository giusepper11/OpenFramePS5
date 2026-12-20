#ifndef OPENFRAME_FSR31_H
#define OPENFRAME_FSR31_H

#include <stddef.h>
#include <stdint.h>

#ifdef OF_ENABLE_RADV
#include <vulkan/vulkan_core.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define OF_FSR_VERSION 1u
#define OF_FSR_MODE_BIT(mode) (1u << (mode))

typedef enum of_fsr_mode {
    OF_BYPASS, OF_UPSCALE, OF_NATIVE_AA, OF_FG, OF_COMBINED
} of_fsr_mode;

typedef enum of_fsr_status {
    OF_FSR_OK, OF_BAD_DESCRIPTOR, OF_BAD_VERSION, OF_NO_BACKEND,
    OF_UNSUPPORTED_MODE, OF_BAD_VIEW, OF_BAD_EXTENT, OF_BAD_TIME,
    OF_MISSING_COLOR, OF_MISSING_DEPTH, OF_MISSING_MOTION, OF_MISSING_OUTPUT,
    OF_BAD_FORMAT, OF_BAD_STATE, OF_BAD_CAMERA, OF_BAD_MOTION, OF_BAD_JITTER,
    OF_BAD_EXPOSURE, OF_BAD_SYNC, OF_NO_PRESENTATION, OF_BAD_UI,
    OF_PENDING, OF_FAILED
} of_fsr_status;

typedef struct of_fsr_caps {
    uint32_t version;
    size_t size;
    uint32_t modes;
    uint32_t upscale_revision, fg_revision; /* Active effects, zero if absent. */
    of_fsr_status unavailable;
} of_fsr_caps;

typedef struct of_fsr_config {
    uint32_t version;
    size_t size;
    uint64_t view;
    void *device, *queue, *presentation;
} of_fsr_config;

typedef enum of_fsr_format {
    OF_RGBA16F = 1, OF_R32F, OF_RG16F, OF_R8, OF_RGBA32F, OF_RG32F
} of_fsr_format;
typedef enum of_fsr_transfer { OF_LINEAR = 1, OF_SRGB } of_fsr_transfer;
typedef enum of_fsr_access { OF_SAMPLE = 1, OF_STORAGE } of_fsr_access;
typedef enum of_fsr_state { OF_READABLE = 1, OF_WRITABLE } of_fsr_state;
typedef enum of_fsr_depth { OF_FORWARD = 1, OF_REVERSED } of_fsr_depth;
typedef enum of_fsr_direction { OF_TO_PREVIOUS = 1, OF_TO_CURRENT } of_fsr_direction;
typedef enum of_fsr_ui { OF_NO_UI = 1, OF_OVERLAY } of_fsr_ui;

typedef struct of_fsr_extent { uint32_t width, height; } of_fsr_extent;
typedef struct of_fsr_image {
    void *handle;
    uint64_t view;
    of_fsr_extent extent;
    of_fsr_format format;
    of_fsr_transfer transfer;
    of_fsr_access access;
    of_fsr_state state;
} of_fsr_image;

typedef struct of_fsr_frame {
    uint32_t version;
    size_t size;
    uint64_t view, id, time_us, delta_us;
    of_fsr_mode mode;
    of_fsr_extent render, display;
    of_fsr_image color, depth, motion, reactive, transparency;
    of_fsr_image real_output, generated_output, overlay;
    of_fsr_ui ui;
    of_fsr_depth depth_range;
    of_fsr_direction direction;
    float motion_scale[2], jitter[2];
    float near_z, far_z, vertical_fov, meters_per_unit, pre_exposure;
    void *ready_fence;
    uint64_t ready_value;
    int reset;
} of_fsr_frame;

typedef struct of_fsr_context of_fsr_context;

typedef enum of_fsr_kind { OF_GENERATED, OF_REAL, OF_ORIGINAL } of_fsr_kind;
typedef enum of_fsr_outcome {
    OF_NO_SLOT, OF_WAITING, OF_MISSED, OF_DISCARDED, OF_QUEUED,
    OF_PRESENTED, OF_REJECTED, OF_DISPLAY_FAILED
} of_fsr_outcome;

typedef struct of_fsr_slot {
    uint64_t view, id, target_us;
    of_fsr_kind kind;
    void *scene, *overlay; /* NULL scene selects the game's original path. */
} of_fsr_slot;

typedef struct of_fsr_schedule {
    uint32_t version;
    size_t size;
    uint64_t real_us;
    /* Callback user data is config.presentation. Zero rejects without use. */
    uint64_t (*now_us)(void *);
    uint64_t (*compose_and_queue)(void *, const of_fsr_slot *);
    of_fsr_status (*retire)(void *, uint64_t);
} of_fsr_schedule;

typedef enum of_fsr_fallback {
    OF_NO_FALLBACK, OF_EFFECT_FAILED, OF_EFFECT_LATE, OF_REAL_REJECTED
} of_fsr_fallback;

typedef struct of_fsr_report {
    uint32_t version;
    size_t size;
    uint64_t id, generated_us, real_us;
    of_fsr_status effect;
    of_fsr_outcome generated, real;
    of_fsr_fallback fallback;
} of_fsr_report;

/* Accepted jobs are driven by poll. Read outcomes through the last retirement. */
of_fsr_status of_fsr_schedule_frame(of_fsr_context *, const of_fsr_frame *,
                                    const of_fsr_schedule *);
of_fsr_status of_fsr_get_report(const of_fsr_context *, of_fsr_report *);

#ifdef OF_ENABLE_RADV
/* Optional local archive. Borrow an enabled Vulkan device and queue zero. */
typedef struct of_fsr_radv_device {
    uint32_t version;
    size_t size;
    VkInstance instance;
    VkPhysicalDevice physical;
    VkDevice device;
    PFN_vkGetInstanceProcAddr resolve;
    uint32_t family;
    int synchronization2; /* 0 legacy, 1 core, 2 KHR */
} of_fsr_radv_device;
typedef struct of_fsr_radv_session of_fsr_radv_session;
of_fsr_status of_fsr_radv_open(const of_fsr_radv_device *, of_fsr_radv_session **);
of_fsr_status of_fsr_radv_create(of_fsr_radv_session *, uint64_t view, void *presentation,
                                 of_fsr_mode, of_fsr_context **);
of_fsr_status of_fsr_radv_metrics(of_fsr_radv_session *, uint64_t *gpu_ns, uint64_t *peak_bytes);
of_fsr_status of_fsr_radv_close(of_fsr_radv_session **);
#endif

of_fsr_status of_fsr_query(of_fsr_caps *caps);
of_fsr_status of_fsr_create(const of_fsr_config *config, of_fsr_context **out);
/* OF_PENDING from submit means retry later. On OF_FAILED, poll before reuse. */
of_fsr_status of_fsr_submit(of_fsr_context *context, const of_fsr_frame *frame);
/* OF_PENDING keeps all borrowed resources live. A terminal result retires them. */
of_fsr_status of_fsr_poll(of_fsr_context *context);
of_fsr_status of_fsr_reset(of_fsr_context *context);
of_fsr_status of_fsr_destroy(of_fsr_context **context);

#ifdef __cplusplus
}
#endif
#endif
