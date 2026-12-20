#!/usr/bin/env bash
set -eu
src=$(dirname "$0")
bash "$src/../sponza/shaders.sh" "$1"
for stage in vert frag; do
    "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.2 --vn "sp_$stage" \
        -o "$1/sp_$stage.h" "$src/hangar.$stage"
done
