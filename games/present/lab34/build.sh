#!/usr/bin/env bash
set -euo pipefail
: "${PS5_PAYLOAD_SDK:?set the homebrew SDK path}" "${OF_NGP_KIT:?set the private graph kit path}"
: "${VULKAN_INCLUDE:?set the directory containing the Vulkan headers}"
here=$(cd "$(dirname "$0")" && pwd)
radv="$here/../../../src/radv"
out=${1:?pass a fresh private output directory}
mkdir -- "$out"
OF_SURFACE14=1 bash "$here/../shader.sh" "$out" --viewer
args=(-V --target-env vulkan1.1 --source-entrypoint main -e CS "$here/hud.comp")
"${GLSLANG_VALIDATOR:-glslangValidator}" "${args[@]}" -o "$out/fixed_hud.spv"
spirv-val --target-env vulkan1.1 "$out/fixed_hud.spv"
"${GLSLANG_VALIDATOR:-glslangValidator}" "${args[@]}" --vn fixed_hud -o "$out/fixed_hud.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
flags=(-std=c99 -O2 -Wall -Wextra -Werror -DLAB_FLOW14 -DLAB_INTEGRATED16
       -I"$here" -I"$out" -I"$radv" -I"$VULKAN_INCLUDE")
"$cc" "${flags[@]}" "$here/main.c" "${OF_LAB34_PROVIDER:-$here/unavailable.c}" \
    "$here/hud.c" "$here/../ngp.c" "$radv/pass.c" -lSceSystemService -o "$out/OpenFrame34.elf"
readelf -h "$out/OpenFrame34.elf"
sha256sum "$out/OpenFrame34.elf"
