#!/usr/bin/env bash
# Build the paired display or embedded texture SDK on Linux/WSL.
set -euo pipefail
profile=compact
units=(pass temporal flow generation layers present compact_api)
headers=(compact compact_hud fsr31 openframe)
if [[ ${1:-} == --embedded ]]; then
    shift
    profile=fg
    units=(pass temporal flow generation layers fg_vulkan)
    headers=(fg fg_vulkan fsr31 openframe)
fi
if [[ $# != 2 || ${1##*/} != inventory.h || ! -s $1 || -z $2 ]]; then
    echo "usage: bash tools/build_compact.sh [--embedded] INVENTORY_DIR/inventory.h PREFIX" >&2
    exit 2
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/precision"
python3 tests/ps5/fp16_inventory.py "$1" "$work/half.h" --modules "$work/precision"
python3 tests/ps5/compact_inventory.py "$work/half.h" "$work/inventory.h" --modules "$work/precision"
for shader in "$work"/precision/*.spv; do spirv-val --target-env vulkan1.2 "$shader"; done

flags=(-DOF_ENABLE_RADV -DSP_PROFILE -DSP_BUDGET)
for option in SP_FP16 SP_COMPACT SP_COMPACT_STABLE SP_COMPACT_DETAIL SP_COMPACT_GUARD SP_COMPACT_PAIR; do
    export "$option=1"
    flags+=("-D$option=1")
done
if [[ $profile == fg ]]; then
    flags+=(-include src/radv/embedded_symbols.h)
    # Only the forward-depth interpolation and optical flow modules are used.
    sed -i '/^{"ffx.*",code/ {
        /ffx_frameinterpolation_debug/d
        /ffx_frameinterpolation_.*forward.spv/! { /ffx_opticalflow_/!d; }
    }' "$work/inventory.h"
    [[ $(grep -c '^{"ffx.*",code' "$work/inventory.h") == 17 ]]
    for shader in layers layers_map compact; do
    "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.1 -DSP_FP16 -DSP_COMPACT --vn "${shader}_spv" \
        --source-entrypoint main -e CS -o "$work/${shader}_spv.h" "src/radv/$shader.comp"
    done
else
    bash tools/compact_shaders.sh "$work"
fi
compiler=("${CC:-cc}")
archiver=${AR:-ar}
if [[ -n ${PS5_VULKAN:-} ]]; then
    export PS5_PAYLOAD_SDK="$PS5_VULKAN/.deps/native/ps5-payload-sdk"
    compiler=(sh "$PS5_VULKAN/tooling/prospero-clang18" -ffunction-sections -fdata-sections)
    flags+=(-Wno-unreachable-code-generic-assoc -I"$PS5_VULKAN/.deps/native/radv-release/include")
    archiver=llvm-ar
fi
objects=()
for unit in "${units[@]}"; do
    "${compiler[@]}" -std=c99 -O2 -Wall -Wextra -Werror "${flags[@]}" -Iinclude -I"$work" \
        -c "src/radv/$unit.c" -o "$work/$unit.o"
    objects+=("$work/$unit.o")
done
"$archiver" rcsD "$work/libopenframe-$profile.a" "${objects[@]}"
mkdir -p "$2/include/openframe" "$2/lib"
for header in "${headers[@]}"; do install -m 644 "include/openframe/$header.h" "$2/include/openframe/"; done
install -m 644 "$work/libopenframe-$profile.a" "$2/lib/"
