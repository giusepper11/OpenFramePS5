#!/usr/bin/env bash
# Run from the repository root with a local Hangar and inventory.h.
set -euo pipefail
d=${OUT:-build/hangar/check}
bash games/hangar/shaders.sh "$d"
flags=()
if [[ ${SP_BUDGET:-0} == 1 ]]; then flags+=(-DSP_BUDGET); fi
if [[ ${SP_FP16:-0} == 1 ]]; then
    mkdir -p "$d/precision"
    python3 tests/ps5/fp16_inventory.py "$2" "$d/precision/inventory.h" --modules "$d/precision"
    for shader in "$d"/precision/*.spv; do spirv-val --target-env vulkan1.2 "$shader"; done
    flags+=(-DSP_FP16 -I"$d/precision")
fi
cc=("${CC:-cc}" "${flags[@]}" -I"$(dirname "$2")" -std=c99 -Wall -Wextra -Werror -O2 -DSP_HANGAR -Igames/sponza -I"$d")
lib=(games/sponza/{camera,render,scene}.c -l:libvulkan.so.1 -lm)
"${cc[@]}" games/hangar/check.c "${lib[@]}" -o "$d/check"
"$d/check" "$1" > "$d/check.bgra"
"${cc[@]}" -DOF_ENABLE_RADV -Iinclude -Isrc/radv games/hangar/test_pair.c \
    games/sponza/{compare,effects}.c src/radv/{pass,temporal,generation,flow,layers,present}.c \
    "${lib[@]}" -o "$d/test_pair"
"$d/test_pair" "$1" > "$d/pair.bgra"
