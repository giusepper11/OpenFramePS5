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
objects=()
lab=34
sources=("$here"/{channel,session,hud}.c "$here/../ngp.c" "$radv/pass.c")
if [[ ${OF_SURFACE42:-0} == 1 ]]; then
    [[ -z ${OF_LAB34_PROVIDER:-} ]] || exit 2
    lab=42
    flags+=(-DLAB_RAGE42 -I"$here/../../../include")
    sources+=("$here/../lab42/rage.c")
fi
for source in "${sources[@]}"; do
    obj="$out/$(basename "$source" .c).o"
    "$cc" "${flags[@]}" -c "$source" -o "$obj"
    objects+=("$obj")
done
archive="$out/libopenframe$lab.a"
elf="$out/OpenFrame$lab.elf"
"${AR:-ar}" rcs "$archive" "${objects[@]}"
local_provider=()
if [[ -n ${OF_LAB34_PROVIDER:-} ]]; then
    local_provider=(-DLAB34_LOCAL "$OF_LAB34_PROVIDER")
fi
"$cc" "${flags[@]}" "$here/main.c" "${local_provider[@]}" "$archive" \
    -lSceSystemService -o "$elf"
readelf -h "$elf"
sha256sum "$elf" "$archive"
