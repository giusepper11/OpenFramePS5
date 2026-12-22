/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "recorder.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while (0)
static struct native_recorder recorder;

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: native-graph-check PACK\n"); return 2; }
    FILE *file = fopen(argv[1], "rb");
    CHECK(file && !fseek(file, 0, SEEK_END));
    long size = ftell(file);
    CHECK(size > 0 && size <= 16 * 1024 * 1024 && !fseek(file, 0, SEEK_SET));
    void *pack = malloc((size_t)size);
    CHECK(pack && fread(pack, 1, (size_t)size, file) == (size_t)size);
    CHECK(!fclose(file));
    CHECK(native_open(&recorder, pack, (uint64_t)size, 3840, 2160, 65536));
    printf("graph address32_hi=%u fixed=%llu images=%llu\n", recorder.graph.address32_hi,
           (unsigned long long)recorder.graph.fixed_bytes,
           (unsigned long long)recorder.graph.images_bytes);
    uint8_t *fixed = calloc(1, (size_t)recorder.graph.fixed_bytes);
    CHECK(fixed);
    uint64_t gpu = ((uint64_t)recorder.graph.address32_hi << 32) | 0x100000u;
    CHECK(native_place(&recorder, fixed, gpu, 0x1000000000ull));
    struct ng_image a, b, scratch, added;
    enum ng_format format = NG_FMT_RGBA8;
    for (uint32_t i = 0; i < recorder.graph.pack->image_count; i++) {
        const struct ngp_image *image = &recorder.graph.images[i];
        if (image->role == NGP_NEWER) {
            CHECK(image->format == NGP_RGBA8 || image->format == NGP_RGBA16F);
            if (image->format == NGP_RGBA16F) format = NG_FMT_RGBA16F;
        }
    }
    CHECK(!ng_image_linear(&a, format, 3840, 2160));
    b = scratch = added = a;
    a.address = 0x2000000000ull; b.address = 0x2100000000ull;
    scratch.address = 0x2200000000ull; added.address = 0x2300000000ull;
#ifdef LAB_HDR64
    CHECK(format == NG_FMT_RGBA16F && a.pitch == 3840 && a.bytes >= 3840*2160*8);
    /* The two write-only roles share a single allocation on the console. */
#ifdef LAB_COMPACT65
    CHECK(!ng_image_tiled(&scratch, NG_FMT_RGBA8, 3840, 2160));
    CHECK(scratch.bytes <= 32*1024*1024);
    scratch.address = 0x2200000000ull;
    added = scratch;
#else
    added.address = scratch.address;
#endif
#endif
    uint32_t *cmd = calloc(100000, sizeof *cmd);
    CHECK(cmd);
    size_t words = 0;
    int generated = -1;
    CHECK(native_record(&recorder, 1, 10, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(words && !generated && !native_reset(&recorder));
    CHECK(!native_record(&recorder, 1, 11, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(native_complete(&recorder));
    CHECK(!native_record(&recorder, 1, 12, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(native_record(&recorder, 1, 11, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(words && generated && native_complete(&recorder));
    CHECK(native_reset(&recorder));
    CHECK(!native_record(&recorder, 2, 0, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(native_place(&recorder, fixed, gpu, 0x1000000000ull));
    CHECK(native_record(&recorder, 2, 0, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(!generated && native_complete(&recorder));
    CHECK(!native_record(&recorder, 2, 1, &a, &b, &scratch, &added, cmd, 1, &words, &generated));
    CHECK(!native_record(&recorder, 2, 1, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(native_place(&recorder, fixed, gpu, 0x1000000000ull));
    CHECK(native_record(&recorder, 3, 0, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    CHECK(native_abandon(&recorder) && !native_complete(&recorder));
    CHECK(!native_record(&recorder, 3, 1, &a, &b, &scratch, &added, cmd, 100000, &words, &generated));
    printf("PASS synthetic command recording; no GPU submission or frame generation\n");
    free(cmd); free(fixed); free(pack);
    return 0;
}
