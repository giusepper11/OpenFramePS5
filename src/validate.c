#include "fsr31_internal.h"
#include <math.h>

static int same(of_fsr_extent a, of_fsr_extent b)
{
    return a.width == b.width && a.height == b.height;
}

static of_fsr_status images(const of_fsr_frame *f, int fg)
{
    const of_fsr_image *inputs[] = { &f->color, &f->depth, &f->motion,
        &f->reactive, &f->transparency, &f->overlay };
    of_fsr_format rgba = f->color.format == OF_RGBA32F ? OF_RGBA32F : OF_RGBA16F;
    of_fsr_format motion = rgba == OF_RGBA32F ? OF_RG32F : OF_RG16F;
    const of_fsr_format formats[] = { rgba, OF_R32F, motion, OF_R8, OF_R8, rgba };
    const of_fsr_status missing[] = { OF_MISSING_COLOR, OF_MISSING_DEPTH, OF_MISSING_MOTION,
        OF_FSR_OK, OF_FSR_OK, OF_BAD_UI };
    const of_fsr_image *real = f->mode == OF_FG ? NULL : &f->real_output;
    const of_fsr_image *generated = fg ? &f->generated_output : NULL;
    const of_fsr_image *outputs[] = {real, generated};
    size_t i;
    if (f->ui != OF_NO_UI && !(fg && f->ui == OF_OVERLAY)) return OF_BAD_UI;
    if (f->ui == OF_NO_UI && f->overlay.handle) return OF_BAD_UI;
    if (f->overlay.handle && f->overlay.handle == f->color.handle) return OF_BAD_UI;
    if (!real && (f->reactive.handle || f->transparency.handle)) return OF_UNSUPPORTED_MODE;
    for (i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
        const of_fsr_image *v = inputs[i];
        int display = (v == &f->color && !real) || v == &f->overlay;
        if (!v->handle) {
            if (v == &f->overlay && f->ui == OF_NO_UI) continue;
            if (missing[i] != OF_FSR_OK) return missing[i];
            continue;
        }
        if (v->view != f->view) return OF_BAD_VIEW;
        if (!same(v->extent, display ? f->display : f->render)) return OF_BAD_EXTENT;
        if (v->format != formats[i] || v->transfer != OF_LINEAR) return OF_BAD_FORMAT;
        if (v->access != OF_SAMPLE || v->state != OF_READABLE ||
            (real && v->handle == real->handle) ||
            (generated && v->handle == generated->handle)) return OF_BAD_STATE;
    }
    for (i = 0; i < 2; ++i) {
        const of_fsr_image *v = outputs[i];
        if (!v) continue;
        if (!v->handle) return OF_MISSING_OUTPUT;
        if (v->view != f->view) return OF_BAD_VIEW;
        if (!same(v->extent, f->display)) return OF_BAD_EXTENT;
        if (v->format != rgba || v->transfer != OF_LINEAR) return OF_BAD_FORMAT;
        if (v->access != OF_STORAGE || v->state != OF_WRITABLE) return OF_BAD_STATE;
    }
    if (real && generated && real->handle == generated->handle) return OF_BAD_STATE;
    return OF_FSR_OK;
}

of_fsr_status of_prepare(const of_fsr_config *config, uint32_t modes,
                         const of_history *h, const of_fsr_frame *f,
                         of_dispatch *out)
{
    of_dispatch d = {0};
    of_fsr_status status;
    int fg, axis;
    if (!f || f->size < sizeof *f) return OF_BAD_DESCRIPTOR;
    if (f->version != OF_FSR_VERSION) return OF_BAD_VERSION;
    if (f->view != config->view) return OF_BAD_VIEW;
    if ((unsigned)f->mode > OF_COMBINED) return OF_UNSUPPORTED_MODE;
    if (f->mode == OF_BYPASS) {
        d.reset = 1;
        *out = d;
        return OF_FSR_OK;
    }
    if (!(modes & OF_FSR_MODE_BIT(f->mode)))
        return modes == OF_FSR_MODE_BIT(OF_BYPASS) ? OF_NO_BACKEND : OF_UNSUPPORTED_MODE;
    fg = f->mode == OF_FG || f->mode == OF_COMBINED;
    if (fg && !config->presentation) return OF_NO_PRESENTATION;
    if (!f->render.width || !f->render.height ||
        f->render.width > f->display.width || f->render.height > f->display.height ||
        (f->mode == OF_NATIVE_AA && !same(f->render, f->display)) ||
        (f->mode != OF_FG && f->mode != OF_NATIVE_AA &&
         (f->render.width == f->display.width || f->render.height == f->display.height)))
        return OF_BAD_EXTENT;
    if (!f->id || !f->delta_us || (!f->reset && h->id &&
        (f->id <= h->id || f->time_us <= h->time_us ||
         f->delta_us != f->time_us - h->time_us))) return OF_BAD_TIME;
    if (!f->ready_fence || !f->ready_value) return OF_BAD_SYNC;
    status = images(f, fg);
    if (status != OF_FSR_OK) return status;
    if ((f->depth_range != OF_FORWARD && f->depth_range != OF_REVERSED) ||
        !(f->near_z > 0 && f->far_z > f->near_z && isfinite(f->far_z)) ||
        !(f->vertical_fov > 0 && f->vertical_fov < 3.14159265f) ||
        !(f->meters_per_unit > 0 && isfinite(f->meters_per_unit))) return OF_BAD_CAMERA;
    if (!(f->pre_exposure > 0 && isfinite(f->pre_exposure))) return OF_BAD_EXPOSURE;
    if (f->direction != OF_TO_PREVIOUS && f->direction != OF_TO_CURRENT) return OF_BAD_MOTION;
    for (axis = 0; axis < 2; ++axis) {
        float scale = f->motion_scale[axis];
        if (!isfinite(scale) || scale == 0) return OF_BAD_MOTION;
        if (!(f->jitter[axis] >= -0.5f && f->jitter[axis] <= 0.5f)) return OF_BAD_JITTER;
        d.scale[axis] = f->direction == OF_TO_CURRENT ? -scale : scale;
    }
    d.delta_ms = (float)f->delta_us / 1000.0f;
    d.near_z = f->depth_range == OF_REVERSED ? f->far_z : f->near_z;
    d.far_z = f->depth_range == OF_REVERSED ? f->near_z : f->far_z;
    d.reset = f->reset || !h->id || h->mode != f->mode || f->id != h->id + 1 ||
              !same(h->render, f->render) || !same(h->display, f->display);
    d.generate = fg && !d.reset && f->delta_us > 1;
    *out = d;
    return OF_FSR_OK;
}
