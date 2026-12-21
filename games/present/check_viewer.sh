#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 || ( $1 != hangar && $1 != sponza ) ]]; then
    echo "usage: bash games/present/check_viewer.sh hangar|sponza SCENE_BIN" >&2
    exit 2
fi
game=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$game/../..")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
flags=()
if [[ -n ${OF_NGP_KIT:-} ]]; then flags+=(-DLAB_NGP "$game/ngp.c"); fi
if [[ $1 == hangar ]]; then flags+=(-DSP_HANGAR); fi
bash "$game/shader.sh" "$out" --viewer
bash "$game/../$1/shaders.sh" "$out"
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -DLAB_HOST \
    -DLAB_VIEWER -DOF_ENABLE_RADV -DSP_IMPORT_TEST "${flags[@]}" -I"$root/src/radv" -I"$root/include" \
    -I"$out" -I"${VULKAN_INCLUDE:-/usr/include}" "$game"/{lab,gpu,viewer,test_viewer}.c \
    "$game"/../sponza/{camera,render,scene}.c "$root/src/radv/pass.c" \
    -pthread -l:libvulkan.so.1 -lm -o "$out/test"
LAB_SCENE="$2" "$out/test"
