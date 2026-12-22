/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_NATIVE_GRAPH_CONVERT_RECORD55_H
#define OPENFRAME_NATIVE_GRAPH_CONVERT_RECORD55_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ng_gpu.h"

enum native_convert55_kind {
    NATIVE_CONVERT55_IN,
    NATIVE_CONVERT55_OUT,
    NATIVE_CONVERT55_REAL
};

static inline const struct ngs_header *
native_convert55_shader(const void *file, uint32_t bytes)
{
    if (!file || (uintptr_t)file % sizeof(uint32_t) || ng_shader_check(file, bytes))
        return NULL;
    const struct ngs_header *shader = file;
    if (shader->binding_count != 2 || shader->workgroup[0] != 8 ||
        shader->workgroup[1] != 8 || shader->workgroup[2] != 1)
        return NULL;
    const struct ngs_binding *src = ng_shader_binding(shader, 0);
    const struct ngs_binding *dst = ng_shader_binding(shader, 1);
    if (!src || !dst || src->type != NGS_STORAGE_BUFFER ||
        dst->type != NGS_STORAGE_BUFFER || src->offset == dst->offset)
        return NULL;
    return shader;
}

/* Keep the aligned NGS data for recording and the copied code resident for
 * dispatch. The caller handles cache visibility and submission. */
static inline int native_convert55_place(const void *file, uint32_t file_bytes,
                                         void *code_cpu, uint64_t code_gpu,
                                         size_t code_capacity)
{
    const struct ngs_header *shader = native_convert55_shader(file, file_bytes);
    if (!shader || !code_cpu || !code_gpu || (code_gpu & 255) ||
        shader->code_bytes > code_capacity)
        return 0;
    memcpy(code_cpu, (const uint8_t *)file + shader->header_bytes, shader->code_bytes);
    return 1;
}

static inline int native_convert55_image(const struct ng_image *image, int tiled)
{
    struct ng_image expected;
    if (!image || !image->address || image->address >> 48 ||
        image->address % (tiled ? 65536u : 4u) || image->format != NG_FMT_RGBA8 ||
        image->layout != (tiled ? NG_TILED : NG_LINEAR))
        return 0;
    const int status = tiled
        ? ng_image_tiled(&expected, NG_FMT_RGBA8, image->width, image->height)
        : ng_image_linear(&expected, NG_FMT_RGBA8, image->width, image->height);
    return !status && image->pitch == expected.pitch && image->bytes >= expected.bytes &&
           image->bytes <= UINT32_MAX && image->address + image->bytes <= (UINT64_C(1) << 48);
}

/* Select the matching NGS variant for the graph dimensions. A recorded table,
 * code address, and both buffers must stay live until GPU completion. */
static inline int native_convert55_record(enum native_convert55_kind kind,
    const void *file, uint32_t file_bytes, uint64_t code_gpu,
    void *table_cpu, uint64_t table_gpu, size_t table_capacity,
    const struct ng_image *src, const struct ng_image *dst, struct ng_words *out)
{
    const struct ngs_header *shader = native_convert55_shader(file, file_bytes);
    if ((unsigned)kind > NATIVE_CONVERT55_REAL || !shader || !code_gpu ||
        !table_cpu || !table_gpu || (table_gpu & 15) || !out ||
        shader->table_bytes > table_capacity ||
        (uint64_t)(uint32_t)table_gpu + shader->table_bytes > (UINT64_C(1) << 32) ||
        !native_convert55_image(src, 0) || !native_convert55_image(dst, kind != NATIVE_CONVERT55_IN) ||
        (src->address < dst->address + dst->bytes && dst->address < src->address + src->bytes))
        return 0;

    const struct ng_image *display = kind == NATIVE_CONVERT55_IN ? src : dst;
    const struct ng_image *graph = kind == NATIVE_CONVERT55_IN ? dst : src;
    if (display->width != 1920 || display->height != 1080 ||
        !((graph->width == 1920 && graph->height == 1080) ||
          (kind != NATIVE_CONVERT55_REAL && graph->width == 2560 && graph->height == 1440) ||
          (kind != NATIVE_CONVERT55_REAL && graph->width == 3840 && graph->height == 2160)))
        return 0;

    if (ng_emit_dispatch(out, shader, code_gpu, table_gpu,
                         (dst->width + 7u) / 8u, (dst->height + 7u) / 8u))
        return 0;

    uint32_t descriptor[4];
    memset(table_cpu, 0, shader->table_bytes);
    ng_desc_storage_buffer(descriptor, src->address, (uint32_t)src->bytes);
    memcpy((uint8_t *)table_cpu + ng_shader_binding(shader, 0)->offset,
           descriptor, sizeof descriptor);
    ng_desc_storage_buffer(descriptor, dst->address, (uint32_t)dst->bytes);
    memcpy((uint8_t *)table_cpu + ng_shader_binding(shader, 1)->offset,
           descriptor, sizeof descriptor);
    return 1;
}

#endif
