#include "fsr31_internal.h"
#include <stdlib.h>

#define CHECK_HEADER(d) do { \
    if (!(d) || (d)->size < sizeof(*(d))) return OF_BAD_DESCRIPTOR; \
    if ((d)->version != OF_FSR_VERSION) return OF_BAD_VERSION; \
} while (0)

of_fsr_status of_fsr_query(of_fsr_caps *caps)
{
    CHECK_HEADER(caps);
    caps->modes = OF_FSR_MODE_BIT(OF_BYPASS);
    caps->upscale_revision = caps->fg_revision = 0;
    caps->unavailable = OF_NO_BACKEND;
    return OF_FSR_OK;
}

struct of_fsr_context {
    of_fsr_config config;
    of_backend backend;
    of_history committed, submitted;
    uint64_t ticket;
    int failed, active;
    of_fsr_schedule schedule;
    of_fsr_report report;
    void *real, *generated, *overlay;
    uint64_t generated_ticket, real_ticket, previous_us;
};

of_fsr_status of_create_backend(const of_fsr_config *config, const of_backend *backend,
                                of_fsr_context **out)
{
    of_fsr_context *ctx;
    CHECK_HEADER(config);
    if (!out) return OF_BAD_DESCRIPTOR;
    if (!config->view) return OF_BAD_VIEW;
    if (backend && (!config->device || !config->queue || !backend->ready ||
                    !backend->record || !backend->poll || !backend->release))
        return OF_NO_BACKEND;
    ctx = malloc(sizeof *ctx);
    if (!ctx) return OF_FAILED;
    *ctx = (of_fsr_context){0};
    ctx->config = *config;
    if (backend) ctx->backend = *backend;
    else ctx->backend.modes = OF_FSR_MODE_BIT(OF_BYPASS);
    *out = ctx;
    return OF_FSR_OK;
}

of_fsr_status of_fsr_create(const of_fsr_config *config, of_fsr_context **out)
{
    return of_create_backend(config, NULL, out);
}

of_fsr_status of_fsr_reset(of_fsr_context *ctx)
{
    if (!ctx) return OF_BAD_DESCRIPTOR;
    if (ctx->ticket || ctx->active) return OF_PENDING;
    ctx->previous_us = 0;
    ctx->committed = (of_history){0};
    return OF_FSR_OK;
}

static of_fsr_status submit(of_fsr_context *ctx, const of_fsr_frame *frame,
                            const of_fsr_schedule *schedule)
{
    of_fsr_status status;
    of_dispatch dispatch;
    of_backend *b;
    if (!ctx) return OF_BAD_DESCRIPTOR;
    if (ctx->ticket || ctx->active) return OF_PENDING;
    b = &ctx->backend;
    status = of_prepare(&ctx->config, b->modes, &ctx->committed, frame, &dispatch);
    if (status != OF_FSR_OK) return status;
    if (frame->mode == OF_BYPASS) return of_fsr_reset(ctx);
    if (schedule) {
        if (!ctx->config.presentation || !schedule->now_us ||
            !schedule->compose_and_queue || !schedule->retire) return OF_NO_PRESENTATION;
        if (!schedule->real_us || (ctx->previous_us && schedule->real_us <= ctx->previous_us))
            return OF_BAD_TIME;
        if (!ctx->previous_us) dispatch.reset = 1;
        if (dispatch.reset || schedule->real_us - ctx->previous_us < 2) dispatch.generate = 0;
    }
    if (b->validate) {
        status = b->validate(b->user, frame, &dispatch);
        if (status != OF_FSR_OK) return status;
    }
    status = b->ready(b->user, frame->ready_fence, frame->ready_value);
    if (status != OF_FSR_OK) return status;
    if (schedule) {
        of_fsr_report r = {0};
        r.version = OF_FSR_VERSION;
        r.size = sizeof r;
        r.id = frame->id;
        r.real_us = schedule->real_us;
        r.real = OF_WAITING;
        r.effect = OF_PENDING;
        if (dispatch.generate) {
            r.generated_us = ctx->previous_us + (r.real_us - ctx->previous_us) / 2;
            r.generated = OF_WAITING;
            if (schedule->now_us(ctx->config.presentation) > r.generated_us) {
                r.generated = OF_MISSED;
                dispatch.generate = 0;
            }
        }
        ctx->active = 1;
        ctx->schedule = *schedule;
        ctx->report = r;
        ctx->real = frame->mode == OF_FG ? frame->color.handle : frame->real_output.handle;
        ctx->generated = dispatch.generate ? frame->generated_output.handle : NULL;
        ctx->overlay = frame->overlay.handle;
    } else {
        ctx->report = (of_fsr_report){0};
    }
    ctx->previous_us = 0;
    if (schedule && frame->ui == OF_OVERLAY) {
        of_fsr_frame scene = *frame;
        scene.overlay = (of_fsr_image){0};
        scene.ui = OF_NO_UI;
        status = b->record(b->user, &scene, &dispatch, &ctx->ticket);
    } else {
        status = b->record(b->user, frame, &dispatch, &ctx->ticket);
    }
    ctx->failed = status != OF_FSR_OK || !ctx->ticket;
    if (ctx->failed) {
        ctx->committed = (of_history){0};
        if (!schedule) return OF_FAILED;
        ctx->report.effect = OF_FAILED;
        return OF_FSR_OK;
    }
    ctx->submitted = (of_history){frame->render, frame->display, frame->mode,
                                  frame->time_us, frame->id};
    return OF_FSR_OK;
}

of_fsr_status of_fsr_submit(of_fsr_context *ctx, const of_fsr_frame *frame)
{
    return submit(ctx, frame, NULL);
}

of_fsr_status of_fsr_schedule_frame(of_fsr_context *ctx, const of_fsr_frame *frame,
                                    const of_fsr_schedule *schedule)
{
    CHECK_HEADER(schedule);
    if (frame && frame->size >= sizeof *frame && frame->mode == OF_BYPASS)
        return OF_UNSUPPORTED_MODE;
    return submit(ctx, frame, schedule);
}

of_fsr_status of_fsr_get_report(const of_fsr_context *ctx, of_fsr_report *report)
{
    CHECK_HEADER(report);
    if (!ctx || !ctx->report.id) return OF_BAD_STATE;
    *report = ctx->report;
    return OF_FSR_OK;
}

static uint64_t enqueue(of_fsr_context *ctx, of_fsr_kind kind, void *scene, uint64_t target)
{
    of_fsr_slot slot = {ctx->config.view, ctx->report.id, target, kind, scene, ctx->overlay};
    return ctx->schedule.compose_and_queue(ctx->config.presentation, &slot);
}

static void retire(of_fsr_context *ctx, uint64_t *ticket, of_fsr_outcome *result)
{
    of_fsr_status status;
    if (!*ticket) return;
    status = ctx->schedule.retire(ctx->config.presentation, *ticket);
    if (status == OF_PENDING) return;
    *ticket = 0;
    *result = status == OF_FSR_OK ? OF_PRESENTED : OF_DISPLAY_FAILED;
}

static of_fsr_status present(of_fsr_context *ctx)
{
    of_fsr_report *r = &ctx->report;
    if (r->real == OF_WAITING) {
        uint64_t now = ctx->schedule.now_us(ctx->config.presentation);
        if (r->generated == OF_WAITING) {
            if (r->effect == OF_FAILED) r->generated = OF_DISCARDED;
            else if (now > r->generated_us) r->generated = OF_MISSED;
            else if (r->effect == OF_FSR_OK) {
                ctx->generated_ticket = enqueue(ctx, OF_GENERATED, ctx->generated, r->generated_us);
                r->generated = ctx->generated_ticket ? OF_QUEUED : OF_REJECTED;
            }
        }
        /* Reserve the original path even if the GPU fence is still outstanding. */
        if (r->effect == OF_PENDING && now < r->real_us) return OF_PENDING;
        if (r->effect == OF_FSR_OK)
            ctx->real_ticket = enqueue(ctx, OF_REAL, ctx->real, r->real_us);
        if (!ctx->real_ticket) {
            r->fallback = r->effect == OF_PENDING ? OF_EFFECT_LATE :
                          r->effect == OF_FAILED ? OF_EFFECT_FAILED : OF_REAL_REJECTED;
            ctx->real_ticket = enqueue(ctx, OF_ORIGINAL, NULL, r->real_us);
        }
        r->real = ctx->real_ticket ? OF_QUEUED : OF_REJECTED;
    }
    retire(ctx, &ctx->generated_ticket, &r->generated);
    retire(ctx, &ctx->real_ticket, &r->real);
    if (ctx->ticket || ctx->generated_ticket || ctx->real_ticket) return OF_PENDING;
    ctx->active = 0;
    ctx->previous_us = r->real_us;
    if (r->fallback || r->real != OF_PRESENTED) {
        ctx->committed = (of_history){0};
        return OF_FAILED;
    }
    return OF_FSR_OK;
}

of_fsr_status of_fsr_poll(of_fsr_context *ctx)
{
    if (!ctx) return OF_BAD_DESCRIPTOR;
    if (ctx->ticket) {
        of_fsr_status status = ctx->backend.poll(ctx->backend.user, ctx->ticket);
        if (status != OF_PENDING) {
            ctx->ticket = 0;
            if (ctx->failed || status != OF_FSR_OK) {
                ctx->committed = (of_history){0};
                if (!ctx->active) return OF_FAILED;
                ctx->report.effect = OF_FAILED;
            } else {
                ctx->committed = ctx->submitted;
                if (ctx->active) ctx->report.effect = OF_FSR_OK;
            }
        }
    }
    if (ctx->active) return present(ctx);
    return ctx->ticket ? OF_PENDING : OF_FSR_OK;
}

of_fsr_status of_fsr_destroy(of_fsr_context **context)
{
    of_fsr_context *ctx;
    if (!context || !*context) return OF_BAD_DESCRIPTOR;
    ctx = *context;
    if (ctx->ticket || ctx->active) return OF_PENDING;
    if (ctx->backend.release) ctx->backend.release(ctx->backend.user);
    free(ctx);
    *context = NULL;
    return OF_FSR_OK;
}
