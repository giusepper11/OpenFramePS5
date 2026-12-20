#!/usr/bin/env bash
set -eu
src=$(dirname "$0")
mkdir -p "$1"
# The RADV compute backend expects the same entry point as the AMD inventory.
storage=()
if [[ ${SP_FP16:-0} == 1 ]]; then storage=(-DSP_FP16=1); fi
if [[ ${SP_COMPACT:-0} == 1 ]]; then storage+=(-DSP_COMPACT=1); fi
passes=(layers layers_map present)
if [[ ${SP_COMPACT_STABLE:-0} == 1 ]]; then
    storage+=(-DSP_COMPACT_STABLE=1)
    passes+=(compact)
fi
if [[ ${SP_COMPACT_DETAIL:-0} == 1 ]]; then storage+=(-DSP_COMPACT_DETAIL=1); fi
if [[ ${SP_COMPACT_GUARD:-0} == 1 ]]; then storage+=(-DSP_COMPACT_GUARD=1); fi
if [[ ${SP_COMPACT_PAIR:-0} == 1 ]]; then storage+=(-DSP_COMPACT_PAIR=1); fi
for pass in "${passes[@]}"; do
    symbol=${pass}_spv
    if [[ $pass == present ]]; then symbol=of_present; fi
    "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.1 "${storage[@]}" --vn "$symbol" \
        --source-entrypoint main -e CS -o "$1/$symbol.h" "$src/../src/radv/$pass.comp"
done
