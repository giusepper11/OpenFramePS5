#!/usr/bin/env bash
set -euo pipefail
: "${OF_NGP_KIT:?}" "${OF_HDR_PACKS:?}"
game=$(realpath "$(dirname "$0")")
root=$(realpath "$game/../..")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
OF_SURFACE14=1 OF_SURFACE63=1 bash "$game/shader.sh" "$out" --viewer
cc -O2 -std=c99 -Wall -Wextra -Werror -DLAB_HOST -DLAB_VIEWER -DLAB_HDR63 \
    -DLAB_NGP -DLAB_FLOW14 -DLAB_HDR_EXPERIMENT -DSP_HANGAR -DOF_ENABLE_RADV \
    -I"$root/src/radv" -I"$root/include" -I"$out" -I"${VULKAN_INCLUDE:-/usr/include}" \
    "$game"/{gpu,ngp,test_hdr63}.c "$root/src/radv/pass.c" -pthread -l:libvulkan.so.1 -o "$out/test"
"$out/test"
