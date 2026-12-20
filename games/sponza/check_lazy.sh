#!/usr/bin/env bash
# Requires a Vulkan ICD supporting VK_EXT_external_memory_host.
set -euo pipefail
if [[ $# != 2 || ${2##*/} != inventory.h || ! -s $2 ]]; then
    echo "usage: bash games/sponza/check_lazy.sh SCENE_BIN INVENTORY_DIR/inventory.h" >&2
    exit 2
fi
d=${OUT:-build/sponza/lazy-check}
bash games/sponza/shaders.sh "$d"
flags=()
if [[ ${SP_BUDGET:-0} == 1 ]]; then flags+=(-DSP_BUDGET); fi
if [[ ${SP_FP16:-0} == 1 ]]; then
    mkdir -p "$d/precision"
    python3 tests/ps5/fp16_inventory.py "$2" "$d/precision/inventory.h" --modules "$d/precision"
    for shader in "$d"/precision/*.spv; do spirv-val --target-env vulkan1.2 "$shader"; done
    flags+=(-DSP_FP16 -I"$d/precision")
fi
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DOF_ENABLE_RADV -DSP_IMPORT_TEST "${flags[@]}" \
    -I"$(dirname "$2")" -I"$d" -Iinclude -Isrc/radv \
    games/sponza/{render,scene,camera,compare,effects,test_lazy}.c \
    src/radv/{pass,temporal,generation,flow,layers,present}.c \
    -l:libvulkan.so.1 -lm -o "$d/test_lazy"
"$d/test_lazy" "$1"
