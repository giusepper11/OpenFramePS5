#!/usr/bin/env bash
set -euo pipefail
: "${OF_NGP_KIT:?set OF_NGP_KIT as for check_viewer.sh}"
game=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$game/../..")
export LAB_SCENE=$(realpath "${1:?pass the Hangar scene.bin}")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
bash "$game/shader.sh" "$out" --viewer
bash "$game/../hangar/shaders.sh" "$out"
common=(-std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -DLAB_HOST
    -DLAB_VIEWER -DOF_ENABLE_RADV -DSP_IMPORT_TEST -DSP_HANGAR -DLAB_BRIDGE
    -I"$root/src/radv" -I"$root/include" -I"$out" -I"${VULKAN_INCLUDE:-/usr/include}"
    "$game"/{lab,gpu,viewer,bridge}.c "$game"/../sponza/{camera,render,scene}.c
    "$root/src/radv/pass.c" -pthread -l:libvulkan.so.1 -lm)
"${CC:-cc}" -DBR_PRODUCER "${common[@]}" -o "$out/send"
"${CC:-cc}" -DLAB_NGP "$game"/{ngp,test_bridge}.c "${common[@]}" -o "$out/receive"
cd "$out"
timeout 240 ./send &
pid=$!
if ! timeout 240 ./receive; then
    kill "$pid" 2>/dev/null || true
    wait "$pid" || true
    exit 1
fi
wait "$pid"
test ! -e surface4.pages
