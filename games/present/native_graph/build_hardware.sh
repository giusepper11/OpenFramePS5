#!/usr/bin/env bash
set -euo pipefail
: "${FGNG_SOURCE:?set the pinned FGNG checkout}" "${PS5_PAYLOAD_SDK:?set the PS5 payload SDK}"
: "${PS5_PLATFORM_INCLUDE:?set the directory containing ps5platform headers}"
: "${AGC_STUB_DIR:?set a directory containing libSceAgc.so and libSceAgcDriver.so}"
: "${PS5_PIE_SCRIPT:?set the PS5 title PIE linker script}"
: "${PS5_APP_CRT:?set the PS5 native title startup object}"
: "${PS5_FP_SOURCE:?set the PS5 platform floating-point source}"
test "$(git -C "$FGNG_SOURCE" rev-parse HEAD)" = 818e3108fc49ed38324f4fdb3623a7db08ff30a0
dir=$(cd "$(dirname "$0")" && pwd)
out=${1:?pass a fresh output directory}
mkdir "$out"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c99 -O2 -Wall -Wextra -Werror -Wno-unused-command-line-argument -nostartfiles -I"$FGNG_SOURCE/gpu" -I"$dir" \
    -I"$PS5_PLATFORM_INCLUDE" "$dir/hardware.c" "$dir/recorder.c" \
    "$FGNG_SOURCE/gpu/ng_graph.c" "$FGNG_SOURCE/gpu/ng_gpu_words.c" "$PS5_FP_SOURCE" "$PS5_APP_CRT" \
    -Wl,-T,"$PS5_PIE_SCRIPT" \
    -L"$AGC_STUB_DIR" -lSceAgc -lSceAgcDriver -lSceVideoOut -lSceSystemService -lkernel -o "$out/native-frame-test.elf"
readelf -h "$out/native-frame-test.elf"
sha256sum "$out/native-frame-test.elf"
