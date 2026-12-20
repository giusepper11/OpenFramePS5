#!/usr/bin/env bash
set -eu
src=$(dirname "$0")
mkdir -p "$1"
for stage in vert frag; do
    "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.1 --vn "sp_$stage" \
        -o "$1/sp_$stage.h" "$src/sponza.$stage"
done
bash "$src/../../tools/compact_shaders.sh" "$1"
