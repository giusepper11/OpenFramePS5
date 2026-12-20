#include "fsr31_internal.h"
#include <math.h>
#include <openframe/openframe.h>

#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static int handles[10];
static of_fsr_config config = { OF_FSR_VERSION, sizeof(of_fsr_config), 1,
                                handles, handles + 1, handles + 2 };

static of_fsr_frame frame(of_fsr_mode mode, uint64_t id, uint64_t view, uint32_t size)
{
    of_fsr_frame f = {0};
    f.version = OF_FSR_VERSION;
    f.size = sizeof f;
    f.view = view;
    f.mode = mode;
    f.id = id;
    f.time_us = id * 16000;
    f.delta_us = 16000;
    f.render = (of_fsr_extent){size, size};
    f.display = (of_fsr_extent){2*size, 2*size};
    if (mode == OF_NATIVE_AA) f.display = f.render;
    f.color = (of_fsr_image){handles+3, view, mode == OF_FG ? f.display : f.render,
        OF_RGBA16F, OF_LINEAR, OF_SAMPLE, OF_READABLE};
    f.depth = (of_fsr_image){handles+4, view, f.render, OF_R32F, OF_LINEAR, OF_SAMPLE, OF_READABLE};
    f.motion = (of_fsr_image){handles+5, view, f.render, OF_RG16F, OF_LINEAR, OF_SAMPLE, OF_READABLE};
    f.real_output = (of_fsr_image){handles+6, view, f.display, OF_RGBA16F,
                                   OF_LINEAR, OF_STORAGE, OF_WRITABLE};
    f.generated_output = f.real_output;
    f.generated_output.handle = handles+7;
    f.ui = OF_NO_UI;
    f.depth_range = OF_REVERSED;
    f.direction = OF_TO_CURRENT;
    f.motion_scale[0] = f.motion_scale[1] = 2;
    f.near_z = f.vertical_fov = f.meters_per_unit = f.pre_exposure = 1;
    f.far_z = 100;
    f.ready_fence = handles+8;
    f.ready_value = id;
    return f;
}

static int validation(void)
{
    of_history h = {{2,2}, {4,4}, OF_COMBINED, 16000, 1};
    of_dispatch d;
    of_fsr_frame f;
    int mode;
    for (mode = OF_BYPASS; mode <= OF_COMBINED; ++mode) {
        f = frame((of_fsr_mode)mode, 2, 1, 2);
        CHECK(of_prepare(&config, 31, &h, &f, &d) == OF_FSR_OK);
        CHECK(d.generate == (mode == OF_COMBINED));
    }
    CHECK(d.delta_ms == 16 && d.scale[0] == -2 && d.near_z == 100 && d.far_z == 1);
    CHECK(of_prepare(&config, 3, &h, &f, &d) == OF_UNSUPPORTED_MODE);
    config.presentation = NULL;
    CHECK(of_prepare(&config, 31, &h, &f, &d) == OF_NO_PRESENTATION);
    config.presentation = handles+2;
#define REJECT(field, value, reason) do { \
    f = frame(OF_COMBINED, 2, 1, 2); f.field = value; \
    CHECK(of_prepare(&config, 31, &h, &f, &d) == reason); \
    CHECK(d.generate && d.delta_ms == 16 && h.id == 1); \
} while (0)
    REJECT(version, 0, OF_BAD_VERSION);
    REJECT(size, sizeof f - 1, OF_BAD_DESCRIPTOR);
    REJECT(view, 2, OF_BAD_VIEW);
    REJECT(color.handle, NULL, OF_MISSING_COLOR);
    REJECT(depth.handle, NULL, OF_MISSING_DEPTH);
    REJECT(motion.handle, NULL, OF_MISSING_MOTION);
    REJECT(generated_output.handle, NULL, OF_MISSING_OUTPUT);
    REJECT(real_output.handle, f.color.handle, OF_BAD_STATE);
    REJECT(color.format, OF_RGBA32F, OF_BAD_FORMAT);
    REJECT(motion.format, OF_RG32F, OF_BAD_FORMAT);
    REJECT(depth.format, OF_R8, OF_BAD_FORMAT);
    REJECT(color.transfer, OF_SRGB, OF_BAD_FORMAT);
    REJECT(motion.view, 2, OF_BAD_VIEW);
    REJECT(depth.extent.width, 5, OF_BAD_EXTENT);
    REJECT(display.width, 0, OF_BAD_EXTENT);
    REJECT(time_us, 16000, OF_BAD_TIME);
    REJECT(delta_us, 1, OF_BAD_TIME);
    REJECT(near_z, 100, OF_BAD_CAMERA);
    REJECT(vertical_fov, NAN, OF_BAD_CAMERA);
    REJECT(pre_exposure, 0, OF_BAD_EXPOSURE);
    REJECT(motion_scale[1], 0, OF_BAD_MOTION);
    REJECT(jitter[0], NAN, OF_BAD_JITTER);
    REJECT(ready_value, 0, OF_BAD_SYNC);
    REJECT(ready_fence, NULL, OF_BAD_SYNC);
    REJECT(ui, OF_OVERLAY, OF_BAD_UI);
    f = frame(OF_COMBINED, 2, 1, 2);
    f.color.format = f.real_output.format = f.generated_output.format = OF_RGBA32F;
    f.motion.format = OF_RG32F;
    CHECK(of_prepare(&config, 31, &h, &f, &d) == OF_FSR_OK && d.generate);
    return 0;
}

typedef struct recorder {
    int ready, records, released, partial;
    of_fsr_status completion;
    of_dispatch last;
} recorder;

static of_fsr_status ready(void *user, void *fence, uint64_t value)
{
    if (fence != handles+8 || !value) return OF_BAD_SYNC;
    return ((recorder *)user)->ready ? OF_FSR_OK : OF_PENDING;
}

static of_fsr_status record(void *user, const of_fsr_frame *f, const of_dispatch *d,
                            uint64_t *ticket)
{
    recorder *r = user;
    if (f->overlay.handle || f->ui != OF_NO_UI) return OF_FAILED;
    r->last = *d;
    ++r->records;
    *ticket = f->id;
    return r->partial ? OF_FAILED : OF_FSR_OK;
}

static of_fsr_status poll_job(void *user, uint64_t ticket)
{
    return ticket ? ((recorder *)user)->completion : OF_FAILED;
}

static void release(void *user)
{
    ++((recorder *)user)->released;
}

static int lifecycle(void)
{
    recorder x = {0}, y = {0};
    of_backend backend = {&x, 31, ready, record, poll_job, release, NULL};
    of_fsr_context *a = NULL, *b = NULL;
    of_fsr_config other = config;
    of_fsr_frame f = frame(OF_COMBINED, 1, 1, 2);
    other.version++;
    CHECK(of_fsr_create(&other, &a) == OF_BAD_VERSION && !a);
    CHECK(of_fsr_create(&config, &a) == OF_FSR_OK);
    CHECK(of_fsr_submit(a, &f) == OF_NO_BACKEND);
    f.mode = OF_BYPASS;
    f.color.handle = NULL;
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK);
    CHECK(of_fsr_destroy(&a) == OF_FSR_OK && !a);
    CHECK(of_create_backend(&config, &backend, &a) == OF_FSR_OK);
    other = config;
    other.view = 2;
    backend.user = &y;
    CHECK(of_create_backend(&other, &backend, &b) == OF_FSR_OK);
    f = frame(OF_COMBINED, 1, 1, 2);
    CHECK(of_fsr_submit(a, &f) == OF_PENDING && !x.records);
    x.ready = y.ready = 1;
    x.completion = OF_PENDING;
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && x.last.reset && !x.last.generate);
    CHECK(of_fsr_poll(a) == OF_PENDING && of_fsr_reset(a) == OF_PENDING);
    CHECK(of_fsr_destroy(&a) == OF_PENDING && a && !x.released);
    CHECK(of_fsr_submit(a, &f) == OF_PENDING && x.records == 1);
    f = frame(OF_FG, 1, 2, 2);
    CHECK(of_fsr_submit(b, &f) == OF_FSR_OK && y.last.reset);
    CHECK(of_fsr_poll(b) == OF_FSR_OK);
    x.completion = OF_FSR_OK;
    CHECK(of_fsr_poll(a) == OF_FSR_OK);
    f = frame(OF_COMBINED, 2, 1, 2);
    f.depth.handle = NULL;
    handles[6] = 99;
    CHECK(of_fsr_submit(a, &f) == OF_MISSING_DEPTH && x.records == 1 && handles[6] == 99);
    f.depth.handle = handles+4;
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && x.last.generate);
    CHECK(of_fsr_poll(a) == OF_FSR_OK && of_fsr_reset(a) == OF_FSR_OK);
    f = frame(OF_FG, 2, 2, 2);
    CHECK(of_fsr_submit(b, &f) == OF_FSR_OK && y.last.generate);
    CHECK(of_fsr_poll(b) == OF_FSR_OK);
    f = frame(OF_COMBINED, 1, 1, 2);
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && x.last.reset);
    CHECK(of_fsr_poll(a) == OF_FSR_OK);
    f = frame(OF_COMBINED, 2, 1, 3);
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && !x.last.generate);
    CHECK(of_fsr_poll(a) == OF_FSR_OK);
    f = frame(OF_FG, 3, 1, 3);
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && !x.last.generate);
    CHECK(of_fsr_poll(a) == OF_FSR_OK);
    f = frame(OF_FG, 4, 1, 3);
    x.partial = 1;
    x.completion = OF_PENDING;
    CHECK(of_fsr_submit(a, &f) == OF_FAILED && x.last.generate);
    CHECK(of_fsr_poll(a) == OF_PENDING && of_fsr_destroy(&a) == OF_PENDING);
    x.partial = 0;
    x.completion = OF_FSR_OK;
    CHECK(of_fsr_poll(a) == OF_FAILED);
    CHECK(of_fsr_submit(a, &f) == OF_FSR_OK && x.last.reset);
    x.completion = OF_FAILED;
    CHECK(of_fsr_poll(a) == OF_FAILED);
    CHECK(of_fsr_destroy(&a) == OF_FSR_OK && !a && x.released == 1);
    CHECK(of_fsr_destroy(&b) == OF_FSR_OK && !b && y.released == 1);
    return 0;
}

typedef struct display {
    uint64_t now;
    of_fsr_slot log[32];
    int pixels[32], count, hold, reject_real, reject_generated, fail_display;
} display;

static uint64_t clock_us(void *user)
{
    return ((display *)user)->now;
}

static uint64_t compose(void *user, const of_fsr_slot *slot)
{
    display *d = user;
    int i = d->count;
    if ((slot->kind == OF_REAL && d->reject_real) ||
        (slot->kind == OF_GENERATED && d->reject_generated) || i >= 32) return 0;
    d->log[i] = *slot;
    /* Synthetic one-channel scene and 50% alpha HUD on a fresh target. */
    d->pixels[i] = slot->scene ? *(int *)slot->scene : 0;
    if (slot->overlay) d->pixels[i] = (d->pixels[i] + *(int *)slot->overlay) / 2;
    return ++d->count;
}

static of_fsr_status displayed(void *user, uint64_t ticket)
{
    display *d = user;
    if (!ticket || ticket > (uint64_t)d->count || d->fail_display) return OF_FAILED;
    return d->hold ? OF_PENDING : OF_FSR_OK;
}

static int presentation(void)
{
    recorder gpu = {0};
    display d = {0};
    of_fsr_config cfg = config;
    of_backend backend = {&gpu, 31, ready, record, poll_job, release, NULL};
    of_fsr_context *ctx = NULL;
    of_fsr_schedule s = {OF_FSR_VERSION, sizeof s, 100, clock_us, compose, displayed};
    of_fsr_report r = {0};
    of_fsr_frame f = frame(OF_COMBINED, 1, 1, 2);
    r.version = OF_FSR_VERSION;
    r.size = sizeof r;
    cfg.presentation = &d;
    gpu.ready = 1;
    handles[6] = 20;
    handles[7] = 40;
    handles[9] = 100;
    f.ui = OF_OVERLAY;
    f.overlay = f.color;
    f.overlay.extent = f.display;
    CHECK(of_create_backend(&cfg, &backend, &ctx) == OF_FSR_OK);
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_BAD_UI);
    f.overlay.handle = handles+9;
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_FSR_OK && !d.count);
    CHECK(of_fsr_poll(ctx) == OF_FSR_OK && d.count == 1);
    CHECK(d.log[0].kind == OF_REAL && d.log[0].target_us == 100 && d.pixels[0] == 60);
    f.id++;
    f.time_us += f.delta_us;
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_BAD_TIME && gpu.records == 1);
    s.real_us = 121;
    d.now = 110;
    d.hold = 1;
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_FSR_OK && gpu.last.generate);
    CHECK(of_fsr_poll(ctx) == OF_PENDING && d.count == 3);
    CHECK(d.log[1].kind == OF_GENERATED && d.log[1].target_us == 110 && d.pixels[1] == 70);
    CHECK(d.log[2].kind == OF_REAL && d.log[2].target_us == 121 && d.pixels[2] == 60);
    CHECK(d.log[1].id == 2 && d.log[2].id == 2 && d.log[2].view == 1);
    CHECK(handles[6] == 20 && handles[7] == 40);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.effect == OF_FSR_OK &&
          r.generated == OF_QUEUED && r.real == OF_QUEUED);
    CHECK(of_fsr_reset(ctx) == OF_PENDING && of_fsr_destroy(&ctx) == OF_PENDING);
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_PENDING && gpu.records == 2);
    d.hold = 0;
    CHECK(of_fsr_poll(ctx) == OF_FSR_OK && d.count == 3);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.generated == OF_PRESENTED &&
          r.real == OF_PRESENTED && !r.fallback);

#define NEXT() do { ++f.id; f.time_us += f.delta_us; s.real_us += 20; \
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_FSR_OK); } while (0)
    gpu.completion = OF_PENDING;
    NEXT();
    d.now = 132;
    CHECK(of_fsr_poll(ctx) == OF_PENDING && d.count == 3);
    gpu.completion = OF_FSR_OK;
    CHECK(of_fsr_poll(ctx) == OF_FSR_OK && d.count == 4 && d.log[3].kind == OF_REAL);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.generated == OF_MISSED);
    d.now = 152;
    NEXT();
    CHECK(!gpu.last.generate && of_fsr_poll(ctx) == OF_FSR_OK && d.count == 5);
    gpu.completion = OF_PENDING;
    NEXT();
    d.now = s.real_us;
    CHECK(of_fsr_poll(ctx) == OF_PENDING && d.count == 6 && d.log[5].kind == OF_ORIGINAL);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.fallback == OF_EFFECT_LATE);
    gpu.completion = OF_FSR_OK;
    CHECK(of_fsr_poll(ctx) == OF_FAILED && d.count == 6);
    CHECK(of_fsr_schedule_frame(ctx, &f, &s) == OF_BAD_TIME);
    NEXT();
    CHECK(gpu.last.reset && of_fsr_poll(ctx) == OF_FSR_OK);
    gpu.partial = 1;
    gpu.completion = OF_PENDING;
    NEXT();
    CHECK(of_fsr_poll(ctx) == OF_PENDING && of_fsr_destroy(&ctx) == OF_PENDING);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.generated == OF_DISCARDED &&
          r.fallback == OF_EFFECT_FAILED && r.real == OF_PRESENTED);
    gpu.partial = 0;
    gpu.completion = OF_FSR_OK;
    CHECK(of_fsr_poll(ctx) == OF_FAILED && d.count == 8);
    f = frame(OF_FG, f.id, 1, 2);
    NEXT();
    CHECK(gpu.last.reset && of_fsr_poll(ctx) == OF_FSR_OK);
    CHECK(!d.log[8].overlay && d.log[8].scene == f.color.handle);
    d.reject_generated = 1;
    NEXT();
    CHECK(of_fsr_poll(ctx) == OF_FSR_OK && d.count == 10);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.generated == OF_REJECTED);
    d.reject_generated = 0;
    d.reject_real = 1;
    NEXT();
    CHECK(of_fsr_poll(ctx) == OF_FAILED && d.count == 12);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.fallback == OF_REAL_REJECTED);
    d.reject_real = 0;
    d.fail_display = 1;
    NEXT();
    CHECK(of_fsr_poll(ctx) == OF_FAILED && d.count == 13);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.real == OF_DISPLAY_FAILED);
    d.fail_display = 0;
    NEXT();
    CHECK(gpu.last.reset && of_fsr_poll(ctx) == OF_FSR_OK);
    f.reset = 1;
    NEXT();
    CHECK(!gpu.last.generate && of_fsr_poll(ctx) == OF_FSR_OK && d.count == 15);
    f.reset = 0;
    f.id++;
    NEXT();
    CHECK(gpu.last.reset && !gpu.last.generate && of_fsr_poll(ctx) == OF_FSR_OK);
    gpu.completion = OF_FAILED;
    NEXT();
    CHECK(gpu.last.generate && of_fsr_poll(ctx) == OF_FAILED && d.count == 17);
    CHECK(of_fsr_get_report(ctx, &r) == OF_FSR_OK && r.generated == OF_DISCARDED &&
          r.fallback == OF_EFFECT_FAILED && r.real == OF_PRESENTED);
    CHECK(of_fsr_reset(ctx) == OF_FSR_OK && of_fsr_destroy(&ctx) == OF_FSR_OK);
#undef NEXT
    return 0;
}

int main(void)
{
    int resource;
    of_frame a = { OF_API_VERSION, 2, 2, 1, &resource, &resource, &resource };
    of_frame b = a;
    of_plan plan;
    of_fsr_caps caps = {0};
    b.timestamp_us = 5;
    CHECK(!validation());
    CHECK(!lifecycle());
    CHECK(!presentation());
    CHECK(of_plan_frame(&a, &b, &plan) == OF_OK);
    CHECK(plan.path == OF_COLOR_DEPTH_MOTION && plan.timestamp_us == 3);
    CHECK(of_fsr_query(NULL) == OF_BAD_DESCRIPTOR);
    CHECK(of_fsr_query(&caps) == OF_BAD_DESCRIPTOR);
    caps.size = sizeof caps;
    CHECK(of_fsr_query(&caps) == OF_BAD_VERSION);
    caps.version = OF_FSR_VERSION;
    CHECK(of_fsr_query(&caps) == OF_FSR_OK);
    CHECK(caps.modes == OF_FSR_MODE_BIT(OF_BYPASS));
    CHECK(!caps.upscale_revision && !caps.fg_revision && caps.unavailable == OF_NO_BACKEND);
    return 0;
}
