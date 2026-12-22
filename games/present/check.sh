#!/usr/bin/env bash
set -euo pipefail
game=$(cd "$(dirname "$0")" && pwd)
radv="$game/../../src/radv"
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror)
"${cc[@]}" "$game/test_video46.c" -lm -o "$out/video46"
"$out/video46"
"${cc[@]}" "$game/native_graph/test_contract66.c" -o "$out/contract66"
"$out/contract66"
"${cc[@]}" -DOF_ENABLE_RADV -I"$radv" -I"$game/../../include" -I"${VULKAN_INCLUDE:-/usr/include}" \
    "$game/test_scene68.c" -o "$out/scene68"
"$out/scene68"
"${cc[@]}" -DOF_ENABLE_RADV -I"$radv" -I"$game/../../include" -I"${VULKAN_INCLUDE:-/usr/include}" \
    "$game/test_scene69.c" -o "$out/scene69"
"$out/scene69"
"${cc[@]}" "$game/test_adaptive.c" -o "$out/adaptive"
"$out/adaptive"
"${cc[@]}" "$game/test_auto51.c" -o "$out/auto51"
"$out/auto51"
"${cc[@]}" "$game/test_auto53.c" -o "$out/auto53"
"$out/auto53"
"${cc[@]}" "$game/test_auto54.c" -o "$out/auto54"
"$out/auto54"
"${cc[@]}" "$game/test_auto61.c" -o "$out/auto61"
"$out/auto61"
for plan in LAB_NORMAL52 LAB_RAMP51 LAB_BURST51 LAB_SOAK59; do
    "${cc[@]}" -DLAB_BENCH9 -DLAB_GUARD61 -D"$plan" "$game"/{lab,test_stream52}.c -o "$out/stream52"
    "$out/stream52"
done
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
