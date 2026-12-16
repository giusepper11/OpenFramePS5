#include <openframe/openframe.h>
#include <stddef.h>

static of_result validate(const of_frame *frame)
{
    if (frame->api_version != OF_API_VERSION) {
        return OF_UNSUPPORTED_VERSION;
    }
    if (!frame->color || !frame->width || !frame->height) {
        return OF_INVALID_ARGUMENT;
    }
    return OF_OK;
}

of_result of_plan_frame(const of_frame *previous, const of_frame *current,
                        of_plan *out)
{
    if (!current || !out) {
        return OF_INVALID_ARGUMENT;
    }
    of_result status = validate(current);
    if (status != OF_OK) {
        return status;
    }
    if (previous) {
        status = validate(previous);
        if (status != OF_OK) {
            return status;
        }
    }

    of_plan plan = { OF_PRESENT_REAL, current->timestamp_us };
    if (previous && previous->width == current->width &&
        previous->height == current->height) {
        if (current->timestamp_us <= previous->timestamp_us) {
            return OF_INVALID_ARGUMENT;
        }
        /* Subtract first to avoid overflowing a 64-bit timestamp sum. */
        uint64_t half = (current->timestamp_us - previous->timestamp_us) / 2;
        if (half) {
            plan.timestamp_us = previous->timestamp_us + half;
            plan.path = OF_COLOR_ONLY;
            if (previous->depth && current->depth) {
                plan.path = previous->motion_vectors && current->motion_vectors
                                ? OF_COLOR_DEPTH_MOTION
                                : OF_COLOR_DEPTH;
            }
        }
    }
    *out = plan;
    return OF_OK;
}
