/* Synthetic adapter. Replace the frame and presentation hooks in a game. */
#include <openframe/fsr31.h>
#include <string.h>

static int present_original(void)
{
    return 0; /* Continue through the game's real-frame path. */
}

static int submit_real(of_fsr_context *ctx, const of_fsr_caps *caps, of_fsr_frame *frame)
{
    of_fsr_status status, completion;
    if ((unsigned)frame->mode > OF_COMBINED ||
        !(caps->modes & OF_FSR_MODE_BIT(frame->mode))) {
        /* Explicit adapter policy for unavailable modes. */
        frame->mode = OF_BYPASS;
    }
    status = of_fsr_submit(ctx, frame);
    if (frame->mode == OF_BYPASS || (status != OF_FSR_OK && status != OF_FAILED))
        return present_original();

    /* This single-job example drains before reuse. In a renderer poll on
     * later ticks while keeping all borrowed views alive. */
    do {
        completion = of_fsr_poll(ctx);
    } while (completion == OF_PENDING);
    if (status != OF_FSR_OK || completion != OF_FSR_OK)
        return present_original();
    /* Connect the game's display path to the completed real output here. */
    return 0;
}

int main(void)
{
    of_fsr_config config;
    of_fsr_caps caps;
    of_fsr_context *ctx = NULL;
    of_fsr_frame frame;
    int result;
    memset(&config, 0, sizeof config);
    memset(&caps, 0, sizeof caps);
    memset(&frame, 0, sizeof frame);
    config.version = caps.version = frame.version = OF_FSR_VERSION;
    config.size = sizeof config;
    caps.size = sizeof caps;
    frame.size = sizeof frame;
    config.view = frame.view = 1;
    /* Supply device, queue and presentation connections before creation. */
    if (of_fsr_query(&caps) != OF_FSR_OK || of_fsr_create(&config, &ctx) != OF_FSR_OK)
        return present_original();
    frame.mode = OF_UPSCALE;
    /* Populate render data here. The portable SDK reports bypass only. */
    result = submit_real(ctx, &caps, &frame);
    if (of_fsr_destroy(&ctx) != OF_FSR_OK) return 1;
    return result;
}
