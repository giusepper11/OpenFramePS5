#!/usr/bin/env bash
set -euo pipefail
: "${FGNG_SOURCE:?set the FGNG source checkout}" "${NGP_PACK:?set the private pack}"
test "$(git -C "$FGNG_SOURCE" rev-parse HEAD)" = 818e3108fc49ed38324f4fdb3623a7db08ff30a0
root=$(cd "$(dirname "$0")/../../.." && pwd)
dir="$root/games/present/native_graph"
out=${1:-"$root/build/native-graph-check"}
mkdir -p "$out"
sources=("$dir/check.c" "$dir/recorder.c" "$FGNG_SOURCE/gpu/ng_graph.c" "$FGNG_SOURCE/gpu/ng_gpu_words.c")
flags=(-std=c99 -O2 -Wall -Wextra -Werror -I"$FGNG_SOURCE/gpu" -I"$dir")
"${CC:-cc}" "${flags[@]}" "${sources[@]}" -o "$out/native-graph-check"
"$out/native-graph-check" "$NGP_PACK"
if [[ -n ${PS5_PAYLOAD_SDK:-} ]]; then
    "$PS5_PAYLOAD_SDK/bin/prospero-clang" "${flags[@]}" "${sources[@]}" -o "$out/native-graph-check.elf"
    readelf -h "$out/native-graph-check.elf"
    sha256sum "$out/native-graph-check.elf"
fi
