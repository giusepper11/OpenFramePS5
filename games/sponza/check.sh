#!/usr/bin/env bash
# Run from the repository root. Optionally supply the packed scene.
set -euo pipefail
src=$(realpath "$(dirname "$0")")
out=$(realpath -m "${OUT:-build/sponza/check}")
mkdir -p "$out"
pack=()
if [[ $# == 1 ]]; then pack=("$(realpath "$1")"); elif [[ $# != 0 ]]; then exit 2; fi
SP_FP16=0 bash "$src/shaders.sh" "$out"
cd "$out"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -I.)
"${cc[@]}" "$src"/{camera,test_camera}.c -lm -o test_camera
./test_camera
"${cc[@]}" "$src"/{pace,test_pace}.c -o test_pace
"${cc[@]}" -DSP_MOTION_TEST "$src"/{motion,camera,test_motion}.c -lm -o test_motion
./test_motion
"${cc[@]}" "$src"/{compare,capture,test_compare}.c -o test_compare
sample=$(mktemp -d)
(cd "$sample" && "$out/test_pace" && "$out/test_compare")
rm -- "$sample"/OpenFrame-Sponza-001-*.bmp
rmdir "$sample"
"${cc[@]}" "$src"/{scene,test_scene}.c -o test_scene
./test_scene "${pack[@]}"
"${cc[@]}" -DSP_RENDER_TEST "$src"/{render,render_test}.c -l:libvulkan.so.1 -lm -o test_render
./test_render
if [[ $# == 1 ]]; then
    "${cc[@]}" "$src"/{scene,camera,render,preview}.c -l:libvulkan.so.1 -lm -o preview
    ./preview "${pack[0]}"
fi
