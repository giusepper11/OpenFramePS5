#!/usr/bin/env bash
# Run with a Vulkan ICD supporting VK_EXT_external_memory_host and ray query.
set -euo pipefail
if [[ $# != 3 || ${3##*/} != inventory.h || ! -s $3 ]]; then
    echo "usage: bash tests/ps5/check_compact.sh SPONZA_BIN HANGAR_BIN INVENTORY_DIR/inventory.h" >&2
    exit 2
fi
export SP_FP16=1 SP_COMPACT=1
out=${OUT:-build/compact/check}
if [[ ${SP_COMPACT_PAIR:-0} == 1 ]]; then
    export SP_COMPACT_GUARD=1 SP_COMPACT_DETAIL=1 SP_COMPACT_STABLE=1
    sdk="$out/sdk"
    if [[ ${SP_EMBEDDED:-0} == 1 ]]; then
        bash tools/build_compact.sh --embedded "$3" "$sdk"
        backend=(src/radv/{pass,present}.c "$sdk/lib/libopenframe-fg.a")
        includes=(-I"$sdk/include" -DSP_EMBEDDED)
    else
        bash tools/build_compact.sh "$3" "$sdk"
        backend=("$sdk/lib/libopenframe-compact.a")
        includes=(-I"$sdk/include")
        "${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DOF_ENABLE_RADV "${includes[@]}" \
            tests/ps5/test_compact_sdk.c "${backend[@]}" -lm -o "$out/test_compact_sdk"
        "$out/test_compact_sdk"
    fi
else
    mkdir -p "$out/precision"
    python3 tests/ps5/fp16_inventory.py "$3" "$out/half.h" --modules "$out/precision"
    python3 tests/ps5/compact_inventory.py "$out/half.h" "$out/inventory.h" --modules "$out/precision"
    for shader in "$out"/precision/*.spv; do spirv-val --target-env vulkan1.2 "$shader"; done
    backend=(src/radv/{pass,temporal,generation,flow,layers,present}.c)
    includes=(-I"$out" -Iinclude)
fi
for game in Sponza Hangar; do
    d="$out/$game"
    flags=()
    if [[ ${SP_COMPACT_STABLE:-0} == 1 ]]; then flags+=(-DSP_COMPACT_STABLE); fi
    if [[ ${SP_COMPACT_DETAIL:-0} == 1 ]]; then flags+=(-DSP_COMPACT_DETAIL); fi
    if [[ ${SP_COMPACT_GUARD:-0} == 1 ]]; then flags+=(-DSP_COMPACT_GUARD); fi
    if [[ ${SP_COMPACT_PAIR:-0} == 1 ]]; then flags+=(-DSP_COMPACT_PAIR); fi
    scene=$1
    if [[ $game == Hangar ]]; then
        flags+=(-DSP_HANGAR)
        scene=$2
    fi
    bash "games/${game,,}/shaders.sh" "$d"
    "${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DOF_ENABLE_RADV -DSP_IMPORT_TEST \
        -DSP_PROFILE -DSP_BUDGET -DSP_COMPACT -DSP_FP16 "${flags[@]}" \
        "${includes[@]}" -I"$d" -Isrc/radv games/sponza/{render,scene,camera,compare,effects,test_compact}.c \
        "${backend[@]}" -l:libvulkan.so.1 -lm -o "$d/test_compact"
    "$d/test_compact" "$scene" >"$d/pair.bgra" 2>"$out/$game.tsv" || { tail "$out/$game.tsv"; exit 1; }
    [[ $(wc -c <"$d/pair.bgra") == 99532800 ]]
    if grep -Eq 'fsr\.|ffx_fsr|rcas\.' "$out/$game.tsv"; then echo 'Unexpected upscale pass' >&2; exit 1; fi
    if [[ ${SP_EMBEDDED:-0} == 1 ]]; then
        grep '^embedded' "$out/$game.tsv"
        continue
    fi
    grep -F 'ffx_opticalflow_compute_optical_flow_advanced_pass' "$out/$game.tsv" >/dev/null
    grep -F 'ffx_frameinterpolation_pass' "$out/$game.tsv" >/dev/null
    grep '^mem_total' "$out/$game.tsv"
done
