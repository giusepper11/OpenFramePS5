/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "convert_record55.h"

struct synthetic_shader {
    struct ngs_header header;
    struct ngs_binding bindings[2];
    uint32_t code[1];
};

static void check_dispatch(const struct synthetic_shader *shader,
    enum native_convert55_kind kind, const struct ng_image *src,
    const struct ng_image *dst)
{
    uint32_t words[64], table[12], reference[4];
    struct ng_words out = { words, words + 64, 0 };
    assert(native_convert55_record(kind, shader, sizeof *shader, 0x10000,
                                   table, UINT64_C(0x300001000), sizeof table,
                                   src, dst, &out));
    assert(out.at - words == NG_DISPATCH_WORDS(1, 1));
    assert(out.at[-7] == 0xc0031500u);
    assert(out.at[-6] == (dst->width + 7) / 8);
    assert(out.at[-5] == (dst->height + 7) / 8);
    assert(out.at[-1] == 0x407u);
    ng_desc_storage_buffer(reference, src->address, (uint32_t)src->bytes);
    assert(!memcmp(table + 8, reference, sizeof reference));
    ng_desc_storage_buffer(reference, dst->address, (uint32_t)dst->bytes);
    assert(!memcmp(table, reference, sizeof reference));
    for (unsigned i = 4; i < 8; ++i)
        assert(table[i] == 0);
}

int main(void)
{
    struct synthetic_shader shader = {
        .header = {
            .magic = NGS_MAGIC, .header_bytes = 80, .code_bytes = 4,
            .wave_size = 32, .workgroup = { 8, 8, 1 }, .user_words = 1,
            .table_bytes = 48, .address32_hi = 3, .binding_count = 2
        },
        .bindings = { { 0, NGS_STORAGE_BUFFER, 16, 32 }, { 1, NGS_STORAGE_BUFFER, 16, 0 } },
        .code = { 0x12345678u }
    };
    uint32_t code = 0;
    assert(!native_convert55_place(&shader, sizeof shader, &code, 0x10004, sizeof code));
    assert(!native_convert55_place(&shader, sizeof shader - 1, &code, 0x10000, sizeof code));
    assert(native_convert55_place(&shader, sizeof shader, &code, 0x10000, sizeof code));
    assert(code == shader.code[0]);

    struct ng_image src, display;
    assert(!ng_image_linear(&src, NG_FMT_RGBA8, 1920, 1080));
    src.address = 0x1000000;
    assert(!ng_image_tiled(&display, NG_FMT_RGBA8, 1920, 1080));
    display.address = 0x2000000;
    check_dispatch(&shader, NATIVE_CONVERT55_REAL, &src, &display);

    static const uint32_t sizes[][2] = { {1920, 1080}, {2560, 1440}, {3840, 2160} };
    struct ng_image graph;
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        assert(!ng_image_linear(&graph, NG_FMT_RGBA8, sizes[i][0], sizes[i][1]));
        graph.address = 0x4000000;
        check_dispatch(&shader, NATIVE_CONVERT55_IN, &src, &graph);
        check_dispatch(&shader, NATIVE_CONVERT55_OUT, &graph, &display);
    }

    /* A single DCB can reference two live tables for the same shader. */
    uint32_t batch_words[128], tables[2][16], first_table[16], reference[4];
    struct ng_words batch = { batch_words, batch_words + 128, 0 };
    struct ng_image second_graph = graph;
    second_graph.address += 0x4000000;
    memset(tables, 0, sizeof tables);
    assert(native_convert55_record(NATIVE_CONVERT55_IN, &shader, sizeof shader,
        0x10000, tables[0], UINT64_C(0x300001000), sizeof tables[0], &src, &graph, &batch));
    memcpy(first_table, tables[0], sizeof first_table);
    assert(native_convert55_record(NATIVE_CONVERT55_IN, &shader, sizeof shader,
        0x10000, tables[1], UINT64_C(0x300001040), sizeof tables[1], &src, &second_graph, &batch));
    ng_emit_done(&batch, UINT64_C(0x300002000), 1);
    assert(!batch.overflow && batch.at - batch_words == 2 * NG_DISPATCH_WORDS(1, 1) + NG_DONE_WORDS);
    assert(!memcmp(tables[0], first_table, sizeof first_table));
    ng_desc_storage_buffer(reference, second_graph.address, (uint32_t)second_graph.bytes);
    assert(!memcmp(tables[1], reference, sizeof reference));

    uint32_t words[64], table[12] = { 123 };
    struct ng_words out = { words, words + 64, 0 };
    assert(!native_convert55_record(NATIVE_CONVERT55_REAL, &shader, sizeof shader,
        0x10000, table, UINT64_C(0x200001000), sizeof table, &src, &display, &out));
    assert(!native_convert55_record(NATIVE_CONVERT55_REAL, &shader, sizeof shader,
        0x10000, table, UINT64_C(0x300001000), sizeof table, &graph, &display, &out));
    assert(!native_convert55_record(NATIVE_CONVERT55_IN, &shader, sizeof shader,
        0x10000, table, UINT64_C(0x300001000), sizeof table, &src, &src, &out));
    assert(out.at == words && table[0] == 123);
    out.end = words + 1;
    assert(!native_convert55_record(NATIVE_CONVERT55_REAL, &shader, sizeof shader,
        0x10000, table, UINT64_C(0x300001000), sizeof table, &src, &display, &out));
    assert(out.overflow && out.at == words && table[0] == 123);
    return 0;
}
