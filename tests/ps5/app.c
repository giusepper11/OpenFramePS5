/* Entry point for the separate PS5 diagnostic title. */
#include "probe.h"
#include "metrics.h"
#include "frozen.h"
#include <errno.h>
#include <ps5platform/klog.h>
#include <ps5platform/libc.h>
#include <stdio.h>
#include <sys/types.h>

extern int sceSystemServiceLoadExec(const char *path, const char *const argv[]);
extern int sceKernelUsleep(unsigned int microseconds);

/* The pinned SDK lacks the newer platform bindings for these Mesa calls. */
int __wrap_mkstemp(char *path)
{
    return ps5_mkstemps(path, 0);
}

ssize_t __wrap_readlink(const char *path, char *buffer, size_t size)
{
    /* No Linux /proc/self/fd on the target. Let Mesa skip device naming. */
    (void)path;
    (void)buffer;
    (void)size;
    errno = ENOSYS;
    return -1;
}

const uint32_t *probe_frozen_fg(size_t *words)
{
    *words = sizeof frozen_fg / sizeof frozen_fg[0];
    return frozen_fg;
}

void probe_difference(unsigned mode, unsigned id, unsigned pass, unsigned binding,
                      unsigned bad, unsigned worst, double maximum, uint32_t actual, uint32_t expected)
{
    char line[192];
    snprintf(line, sizeof line,
             "[OpenFrame] diff mode=%u frame=%u pass=%u binding=%u bad=%u worstWord=%u maxE12=%llu actual=%08x expected=%08x\n",
             mode,id,pass,binding,bad,worst,(unsigned long long)(maximum*1e12+.5),actual,expected);
    sceKernelDebugOutText(0,line);
}

static int flow_parity(const char *name, const struct comparison *c, unsigned expected)
{
    char line[192];
    snprintf(line, sizeof line,
             "[OpenFrame] parity=%s vectors=%u badVectors=%u badScores=%u badHistory=%u badCounters=%u scoreMaxE9=%llu\n",
             name,c->vectors,c->bad_vectors,c->bad_scores,c->bad_history,c->bad_counters,
             (unsigned long long)(c->score_max*1e9+.5));
    sceKernelDebugOutText(0,line);
    return c->vectors == expected && !c->bad_vectors && !c->bad_scores && !c->bad_history && !c->bad_counters;
}

static struct pixel_error errors[8];

int probe_output(unsigned frame, const float *rgba, uint32_t side)
{
    if (frame >= 8 || side != (frame < 4 ? 64u : 128u)) return 0;
    unsigned offset = frame < 4 ? frame*64*64 : 4*64*64 + (frame-4)*128*128;
    return compare_rgba(errors + frame, rgba, frozen + 4*offset, side*side);
}

int video_finish(void);

int main(void)
{
    static const char *const paths[] = {"legacy", "core", "KHR"};
    char line[512];
    probe_report report;

    sceKernelDebugOutText(0, "[OpenFrame] build=15 RADV VideoOut probe starting, application API 1.4\n");
    int passed = probe_ps5_radv(&report);
    snprintf(line, sizeof line,
             "[OpenFrame] device=%s api=%u.%u.%u driver=%u queue=%u timestampBits=%u subgroup=%u\n",
             report.device.deviceName, VK_API_VERSION_MAJOR(report.device.apiVersion),
             VK_API_VERSION_MINOR(report.device.apiVersion), VK_API_VERSION_PATCH(report.device.apiVersion),
             report.device.driverVersion, report.queue_family, report.timestamp_bits, report.subgroup_size);
    sceKernelDebugOutText(0, line);
    snprintf(line, sizeof line,
             "[OpenFrame] stage=%s result=%d shader=%s format=%d missingFeatures=%x missingSubgroups=%x\n",
             report.stage, (int)report.result, report.shader ? report.shader : "none",
             (int)report.missing_format, report.missing_flags, report.missing_subgroups);
    sceKernelDebugOutText(0, line);
    for (unsigned i = 0; i < report.temporal_frames; ++i) {
        const struct pixel_error *e = errors + i;
        unsigned side = i < 4 ? 64 : 128;
        snprintf(line, sizeof line,
                 "[OpenFrame] mode=%s frame=%u hash=%08x badPixels=%u badChannels=%u "
                 "maxE12=%llu meanE12=%llu worst=%u,%u,%u\n",
                 i < 4 ? "aa" : "upscale", i%4+1, report.hashes[i], e->failed_pixels,
                 e->failed_components, (unsigned long long)(e->maximum*1e12 + .5),
                 (unsigned long long)(e->sum*1e12/(4*side*side) + .5),
                 e->worst_component/4%side, e->worst_component/4/side, e->worst_component%4);
        sceKernelDebugOutText(0, line);
        if (e->failed_pixels || (i%4 == 3 && report.hashes[i] != report.hashes[i-3])) passed = 0;
    }
    snprintf(line, sizeof line,
             "[OpenFrame] frames=%u passes=%u peakAA=%llu peakUpscale=%llu staging=%llu bytes\n",
             report.temporal_frames, report.temporal_passes,
             (unsigned long long)report.peak_bytes[0], (unsigned long long)report.peak_bytes[1],
             (unsigned long long)report.staging_bytes);
    sceKernelDebugOutText(0, line);
    if (report.subgroup_size != 32 && report.subgroup_size != 64) passed = 0;
    for (unsigned i = 0; i < report.flow_frames; ++i) {
        const struct flow_sample *sample = report.flow + i;
        snprintf(line, sizeof line,
                 "[OpenFrame] flow=%u scoreE6=%u history=%x moving=%u matched=%u\n",
                 i, sample->score_millionths, sample->history, sample->moving, sample->match);
        sceKernelDebugOutText(0, line);
    }
    snprintf(line, sizeof line, "[OpenFrame] flowFrames=%u passes=%u bindings=%u peak=%llu bytes\n",
             report.flow_frames, report.flow_passes, report.flow_bindings, (unsigned long long)report.flow_peak);
    sceKernelDebugOutText(0, line);
    snprintf(line, sizeof line, "[OpenFrame] histograms=%u normalizationMaxE12=%llu\n",
             report.histograms, (unsigned long long)(report.normalization_max*1e12+.5));
    sceKernelDebugOutText(0,line);
    snprintf(line, sizeof line, "[OpenFrame] thresholdE6=%u,%u decisions=%u,%u\n",
             report.threshold_scores[0],report.threshold_scores[1],report.threshold_bits[0],report.threshold_bits[1]);
    sceKernelDebugOutText(0,line);
    if (report.histograms != 216) passed = 0;
    int control = flow_parity("control", &report.control, 3072);
    int qualified = passed && control;
    for (unsigned i = 0; i < 2; ++i) {
        const struct fg_sample *s = report.fg+i;
        snprintf(line, sizeof line, "[OpenFrame] FG=%s real=%u upscale=%u prep=%u passes=%u generated=%u rgb=%08x,%08x peak=%llu\n",
                 i ? "combined" : "external", s->real, s->upscales, s->preparations, s->passes,
                 s->generated, s->hashes[0], s->hashes[1], (unsigned long long)s->peak);
        sceKernelDebugOutText(0, line);
        const char *name = i ? "combined" : "external";
        int local = flow_parity(name, &s->flow, 1024) && s->records == 102 &&
                    s->final_pixels == 32768 && !s->failed;
        int eligible = passed && control && local;
        if (!eligible) qualified = 0;
        snprintf(line, sizeof line,
                 "[OpenFrame] compare=%s records=%u failed=%u finalPixels=%u badRGB=%u maxE12=%llu meanE12=%llu local=%s gate=%s\n",
                 name,s->records,s->failed,s->final_pixels,s->bad_pixels,
                 (unsigned long long)(s->maximum*1e12+.5),
                 (unsigned long long)(s->sum*1e12/(3*32768)+.5),
                 local ? "PASS" : "FAIL",eligible ? "PASS" : "REJECT");
        sceKernelDebugOutText(0,line);
    }
    snprintf(line, sizeof line, "[OpenFrame] sets=%u slots=%u rollback=%u live=%u\n",
             report.bound_sets, report.bound_slots, report.cleanup_checks, report.live_objects);
    sceKernelDebugOutText(0, line);
    int video = video_finish();
    snprintf(line, sizeof line,
             "[OpenFrame] functional=%s sync=%s pipelines=%u pixels=%u expected=%u observed=%u fgParity=%s display=%s game=%s\n",
             passed ? "PASS" : "FAIL", paths[report.sync], report.pipelines,
             report.pixels_checked, report.expected, report.observed, qualified ? "PASS" : "REJECT", video ? "PASS" : "FAIL",
             report.game_passed ? "PASS" : "FAIL");
    sceKernelDebugOutText(0, line);
    /* Both returning to the CRT and _exit raised SIGSYS on Slim 13.60.
     * Request asynchronous title termination and wait for the shell. */
    sceKernelDebugOutText(0, "[OpenFrame] build=15 requesting shell exit\n");
    int result = sceSystemServiceLoadExec("exit", NULL);
    snprintf(line, sizeof line, "[OpenFrame] shell exit request returned %#x\n", (unsigned)result);
    sceKernelDebugOutText(0, line);
    for (;;) sceKernelUsleep(250000);
}
