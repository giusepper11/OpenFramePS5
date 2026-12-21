#!/usr/bin/env bash
set -euo pipefail
game=$(cd "$(dirname "$0")" && pwd)
radv="$game/../../src/radv"
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror)
"${cc[@]}" "$game/test_adaptive.c" -o "$out/adaptive"
"$out/adaptive"
"${cc[@]}" "$game"/{lab,test_recovery}.c -o "$out/recovery"
"$out/recovery"
"${cc[@]}" "$game/test_quality.c" -o "$out/quality"
"$out/quality"
"${cc[@]}" "$game/test_visual33.c" -o "$out/visual33"
"$out/visual33"
"${cc[@]}" "$game"/{lab,test_lab}.c -o "$out/plan"
"$out/plan"
"${cc[@]}" "$game"/{lab,test_handoff_exit}.c -o "$out/handoff-exit"
"$out/handoff-exit"
bash "$game/shader.sh" "$out"
"${cc[@]}" -D_POSIX_C_SOURCE=200809L -DLAB_HOST -I"$radv" -I"$out" \
    -I"${VULKAN_INCLUDE:-/usr/include}" "$game"/{lab,gpu,producer,test_gpu}.c \
    "$radv/pass.c" -pthread -l:libvulkan.so.1 -o "$out/gpu"
"$out/gpu"
