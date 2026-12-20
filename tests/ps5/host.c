#include "probe.h"
#include "fg-metrics.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* Exercise the standalone entry with the host loader in place of the PS5 ICD. */
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance, const char *name)
{
    return vkGetInstanceProcAddr(instance, name);
}

static VKAPI_ATTR void VKAPI_CALL no_quad(VkPhysicalDevice gpu, VkPhysicalDeviceProperties2 *properties)
{
    vkGetPhysicalDeviceProperties2(gpu, properties);
    VkPhysicalDeviceSubgroupProperties *subgroup = properties->pNext;
    subgroup->supportedOperations &= ~VK_SUBGROUP_FEATURE_QUAD_BIT;
}

static VKAPI_ATTR void VKAPI_CALL no_atomic(VkPhysicalDevice gpu, VkFormat format, VkFormatProperties *properties)
{
    vkGetPhysicalDeviceFormatProperties(gpu, format, properties);
    properties->optimalTilingFeatures &= ~VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT;
}

static int fault;
static const char *paths[] = { "legacy", "core", "KHR" };

static VKAPI_ATTR VkResult VKAPI_CALL no_extensions(VkPhysicalDevice gpu, const char *layer,
                                                    uint32_t *count, VkExtensionProperties *extensions)
{
    (void)gpu;
    (void)layer;
    (void)extensions;
    *count = 0;
    return VK_SUCCESS;
}

static int has_khr_sync(VkPhysicalDevice gpu)
{
    VkExtensionProperties extensions[512];
    uint32_t count = 512;
    if (vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, extensions) != VK_SUCCESS) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (strcmp(extensions[i].extensionName, VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME)) continue;
        VkPhysicalDeviceSynchronization2Features sync = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES
        };
        VkPhysicalDeviceFeatures2 features = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &sync
        };
        vkGetPhysicalDeviceFeatures2(gpu, &features);
        return sync.synchronization2;
    }
    return 0;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL device_proc(VkDevice device, const char *name)
{
    if (fault == 3 && !strcmp(name, "vkCreateComputePipelines")) return NULL;
    if (fault == 5 && !strncmp(name, "vkCmdPipelineBarrier2", 21)) return NULL;
    if (fault == 6 && !strncmp(name, "vkQueueSubmit2", 14)) return NULL;
    return vkGetDeviceProcAddr(device, name);
}

static VKAPI_ATTR void VKAPI_CALL no_sync(VkPhysicalDevice gpu, VkPhysicalDeviceFeatures2 *features)
{
    vkGetPhysicalDeviceFeatures2(gpu, features);
    VkPhysicalDeviceSynchronization2Features *sync = features->pNext;
    if (sync) sync->synchronization2 = VK_FALSE;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL filtered(VkInstance instance, const char *name)
{
    if (fault == 1 && !strcmp(name, "vkGetPhysicalDeviceProperties2")) return (PFN_vkVoidFunction)no_quad;
    if (fault == 2 && !strcmp(name, "vkGetPhysicalDeviceFormatProperties")) return (PFN_vkVoidFunction)no_atomic;
    if (fault == 4 && !strcmp(name, "vkGetPhysicalDeviceFeatures2")) return (PFN_vkVoidFunction)no_sync;
    if (fault == 7 && !strcmp(name, "vkEnumerateDeviceExtensionProperties"))
        return (PFN_vkVoidFunction)no_extensions;
    if (!strcmp(name, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)device_proc;
    return vkGetInstanceProcAddr(instance, name);
}

static uint32_t *fg_data;
static size_t fg_words;
const uint32_t *probe_frozen_fg(size_t *words)
{
    *words = fg_words;
    return fg_data;
}

void probe_difference(unsigned mode, unsigned id, unsigned pass, unsigned binding,
                      unsigned bad, unsigned worst, double maximum, uint32_t actual, uint32_t expected)
{
    fprintf(stderr, "mode=%u frame=%u pass=%u binding=%u bad=%u worst=%u max=%g actual=%08x expected=%08x\n",
            mode,id,pass,binding,bad,worst,maximum,actual,expected);
}

static FILE *capture;
int probe_output(unsigned frame, const float *rgba, uint32_t side)
{
    (void)frame;
    return !capture || fwrite(rgba, 16, side*side, capture) == side*side;
}

int main(int argc, char **argv)
{
    struct pixel_error error;
    uint32_t reference[8] = {0};
    float control[8] = {0,0,0,0.000009f,0.000011f,0,0,1};
    if (!compare_rgba(&error, control, reference, 2) || error.failed_pixels != 1 ||
        error.failed_components != 2 || error.maximum != 1 || error.worst_component != 7 ||
        !(error.sum > 1.000019 && error.sum < 1.000021)) return 1;
    uint32_t words[8] = {0};
    memcpy(words, control, sizeof words);
    compare_binding(&error, words, reference, 2, 4, 2);
    if (error.failed_pixels != 1 || error.failed_components != 1 || error.worst_component != 4) return 1;
    compare_binding(&error, words, reference, 2, 4, 1);
    if (error.failed_components != 2) return 1;
    words[0] = 1;
    compare_binding(&error, words, reference, 1, 1, 0);
    if (!error.failed_pixels) return 1;
    if (argc == 3 && !strcmp(argv[1], "--fg")) {
        FILE *file = fopen(argv[2], "rb");
        if (!file || fseek(file, 0, SEEK_END)) return 1;
        long bytes = ftell(file);
        if (bytes <= 0 || bytes%4 || fseek(file, 0, SEEK_SET)) return 1;
        fg_words = (size_t)bytes/4;
        fg_data = malloc((size_t)bytes);
        if (!fg_data || fread(fg_data, 4, fg_words, file) != fg_words || fclose(file)) return 1;
    }
    if (argc == 2 && !(capture = fopen(argv[1], "wb"))) return 1;
    probe_report check = {0};
    float bins[9*256];
    for (unsigned i = 0; i < 9*256; ++i) bins[i] = 1.f/256;
    if (!check_histograms(&check, bins) || check.histograms != 9) return 1;
    bins[8*256+255] *= 2;
    if (check_histograms(&check, bins)) return 1;
    probe_report standalone;
    if (!probe_ps5_radv(&standalone) || standalone.pipelines != 49 ||
        standalone.histograms != 216 || standalone.flow_frames != 12 || standalone.flow_passes != 288 || standalone.flow_bindings != 102 ||
        standalone.flow_peak <= standalone.staging_bytes ||
        standalone.temporal_passes != 56 || standalone.temporal_frames != 8 ||
        standalone.hashes[0] != standalone.hashes[3] || standalone.hashes[4] != standalone.hashes[7] ||
        !standalone.staging_bytes || standalone.peak_bytes[0] <= standalone.staging_bytes ||
        standalone.peak_bytes[1] <= standalone.peak_bytes[0] ||
        standalone.cleanup_checks != 2 || standalone.live_objects ||
        standalone.bound_slots != 414 || standalone.bound_sets != 49 ||
        standalone.application_api != PROBE_API_TARGET || standalone.pixels_checked != 1024) {
        fprintf(stderr, "standalone: %s (%d) at pixel %u\n", standalone.stage,
                standalone.result, standalone.pixels_checked);
        return 1;
    }
    printf("SCD histograms=%u max normalization error=%g\n", standalone.histograms, standalone.normalization_max);
    printf("Optical flow: %u steps, %u bindings, %s\n", standalone.flow_passes, standalone.flow_bindings,
           standalone.subgroup_size == 32 || standalone.subgroup_size == 64 ?
           "motion and scene controls checked" : "schedule only, unsupported wave size");
    for (unsigned i = 0; i < standalone.flow_frames; ++i) {
        const struct flow_sample *sample = standalone.flow+i;
        printf("flow=%u scoreE6=%u history=%x moving=%u matched=%u\n",
               i, sample->score_millionths, sample->history, sample->moving, sample->match);
    }
    for (unsigned i = 0; i < 2; ++i) {
        const struct fg_sample *s = standalone.fg+i;
        printf("FG=%s real=%u upscale=%u prep=%u passes=%u generated=%u rgb=%08x,%08x peak=%llu\n",
                 i ? "combined" : "external", s->real, s->upscales, s->preparations, s->passes,
                 s->generated, s->hashes[0], s->hashes[1], (unsigned long long)s->peak);
        if (s->real != 4 || s->upscales != i*4 || s->preparations != 4 || s->passes != 24 ||
            s->generated != 2 || !s->peak) return 1;
    }
    if (fg_data) {
        free(fg_data);
        const struct comparison *c = &standalone.control;
        printf("control vectors=%u bad=%u scores=%u history=%u counters=%u\n",
               c->vectors,c->bad_vectors,c->bad_scores,c->bad_history,c->bad_counters);
        int failed = c->bad_vectors || c->bad_scores || c->bad_history || c->bad_counters;
        for (unsigned i = 0; i < 2; ++i) {
            const struct fg_sample *s = standalone.fg+i;
            printf("mode=%u records=%u failed=%u pixels=%u bad=%u max=%g\n",
                   i,s->records,s->failed,s->final_pixels,s->bad_pixels,s->maximum);
            if (s->failed || s->final_pixels != 32768) failed = 1;
        }
        return failed;
    }
    if (capture) return fclose(capture) != 0;
    printf("Application 1.4, host device %u.%u, synchronization path %s, %u pixels\n",
           VK_API_VERSION_MAJOR(standalone.device.apiVersion), VK_API_VERSION_MINOR(standalone.device.apiVersion),
           paths[standalone.sync], standalone.pixels_checked);
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_2 };
    VkInstanceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance instance;
    if (vkCreateInstance(&info, NULL, &instance) != VK_SUCCESS) return 1;
    uint32_t count = 1;
    VkPhysicalDevice gpu;
    int ok = 0;
    VkResult result = vkEnumeratePhysicalDevices(instance, &count, &gpu);
    if ((result == VK_SUCCESS || result == VK_INCOMPLETE) && count) {
        probe_report r;
        ok = probe_radv(filtered, instance, app.apiVersion, gpu, &r);
        printf("Host only: %s, queue %u, timestamp bits %u, subgroup %u, %u pipelines, %s %s (%d)\n",
               r.device.deviceName, r.queue_family, r.timestamp_bits, r.subgroup_size, r.pipelines,
               r.stage, r.shader ? r.shader : "", (int)r.result);
        printf("Application 1.2, synchronization path %s, %u pixels\n", paths[r.sync], r.pixels_checked);
        const probe_sync expected = has_khr_sync(gpu) ? PROBE_KHR : PROBE_LEGACY;
        ok = ok && r.pipelines == 49 && r.sync == expected && r.pixels_checked == 1024;
        if (standalone.device.apiVersion >= VK_API_VERSION_1_3) ok = ok && standalone.sync == PROBE_CORE;
        fault = 1;
        ok = ok && !probe_radv(filtered, instance, app.apiVersion, gpu, &r) &&
             (r.missing_subgroups & VK_SUBGROUP_FEATURE_QUAD_BIT);
        fault = 2;
        ok = ok && !probe_radv(filtered, instance, app.apiVersion, gpu, &r) &&
             r.missing_format == VK_FORMAT_R32_UINT &&
             (r.missing_flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_ATOMIC_BIT);
        fault = 3;
        ok = ok && !probe_radv(filtered, instance, app.apiVersion, gpu, &r) &&
             !strcmp(r.stage, "missing vkCreateComputePipelines");
        for (fault = 4; ok && fault <= 7; ++fault) {
            ok = probe_radv(filtered, instance, app.apiVersion, gpu, &r) &&
                 r.sync == PROBE_LEGACY && r.pixels_checked == 1024;
            printf("Fallback control %d, path %s, %u pixels, %s\n", fault, paths[r.sync], r.pixels_checked, r.stage);
        }
    }
    vkDestroyInstance(instance, NULL);
    return ok ? 0 : 1;
}
