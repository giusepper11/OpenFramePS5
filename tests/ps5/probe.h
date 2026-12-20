#ifndef OPENFRAME_RADV_PROBE_H
#define OPENFRAME_RADV_PROBE_H

#include <vulkan/vulkan_core.h>

#define PROBE_API_TARGET VK_MAKE_API_VERSION(0, 1, 4, 0)
typedef enum probe_sync { PROBE_LEGACY, PROBE_CORE, PROBE_KHR } probe_sync;

enum { FLOW_FRAMES = 12 };
struct flow_sample {
    uint32_t score_millionths, history, moving, match;
};

struct comparison {
    unsigned vectors, bad_vectors, bad_scores, bad_history, bad_counters;
    double score_max;
};

struct fg_sample {
    uint32_t real, upscales, preparations, passes, generated, hashes[2];
    VkDeviceSize peak;
    struct comparison flow;
    unsigned records, failed, final_pixels, bad_pixels;
    double maximum, sum;
};

typedef struct probe_report {
    const char *stage;
    const char *shader;
    VkResult result;
    VkPhysicalDeviceProperties device;
    VkFormat missing_format;
    VkFormatFeatureFlags missing_flags;
    VkSubgroupFeatureFlags missing_subgroups;
    uint32_t subgroup_size, queue_family, timestamp_bits, pipelines;
    uint32_t application_api, bound_sets, bound_slots, cleanup_checks, live_objects;
    uint32_t temporal_passes, temporal_frames, hashes[8];
    VkDeviceSize peak_bytes[2], staging_bytes;
    struct flow_sample flow[FLOW_FRAMES];
    uint32_t flow_frames, flow_passes, flow_bindings;
    unsigned histograms, threshold_scores[2], threshold_bits[2];
    double normalization_max;
    VkDeviceSize flow_peak;
    struct comparison control;
    struct fg_sample fg[2];
    int game_passed;
    probe_sync sync;
    uint32_t pixels_checked, expected, observed;
} probe_report;

const uint32_t *probe_frozen_fg(size_t *words);
void probe_difference(unsigned mode, unsigned id, unsigned pass, unsigned binding,
                      unsigned bad, unsigned worst, double maximum, uint32_t actual, uint32_t expected);
int probe_output(unsigned frame, const float *rgba, uint32_t side);
int probe_ps5_radv(probe_report *report);

/* Borrow a Vulkan 1.2+ instance and one of its physical devices. The caller
 * supplies the instance resolver, including the static RADV ICD entry. */
int probe_radv(PFN_vkGetInstanceProcAddr resolve, VkInstance instance,
               uint32_t application_api, VkPhysicalDevice physical, probe_report *report);
#endif
