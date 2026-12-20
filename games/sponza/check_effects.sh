#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 && ( $# != 3 || $3 != --smoke ) ]]; then
    echo "usage: bash games/sponza/check_effects.sh SCENE_BIN INVENTORY_H [--smoke]" >&2
    exit 2
fi
src=$(realpath "$(dirname "$0")")
root=$(realpath "$src/../..")
out=$(realpath -m "${OUT:-build/sponza/effects-check}")
scene=$(realpath "$1")
inventory=$(realpath "$2")
[[ -s "$inventory" && ${inventory##*/} == inventory.h ]] || exit 2
mkdir -p "$out"
SP_FP16=0 bash "$src/shaders.sh" "$out"
cd "$out"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -I"$(dirname "$inventory")" -I"$root/src/radv")
lib=("$root"/src/radv/{pass,temporal,generation,flow}.c -l:libvulkan.so.1 -lm)
"${cc[@]}" "$root/tests/ps5/test_generation.c" "${lib[@]}" -o test_generation
./test_generation
"${cc[@]}" -I. "$root/tests/ps5/test_layers.c" "$root/src/radv/layers.c" "${lib[@]}" -o test_layers
./test_layers
"${cc[@]}" -DOF_ENABLE_RADV -I. -I"$root/include" "$root"/src/radv/{layers,present}.c \
    "$src"/{render,scene,camera,effects,compare,capture,test_effects}.c "${lib[@]}" -o test_effects
./test_effects "$scene" "${@:3}"
