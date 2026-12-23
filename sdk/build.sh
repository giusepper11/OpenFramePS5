#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build a local-use archive without either viewer, RADV or game assets.
set -euo pipefail
[[ $# == 2 ]] || { echo "usage: bash sdk/build.sh PS5_VULKAN NEW_OUTPUT" >&2; exit 2; }
root=$(realpath "$1")
sdk=$(cd "$(dirname "$0")" && pwd)
native="$sdk/../games/present/native_graph"
export PS5_PAYLOAD_SDK="$root/.deps/native/ps5-payload-sdk"
: "${FGNG_SOURCE:?set FGNG_SOURCE}" "${OF_NGP_KIT:?set OF_NGP_KIT}"
[[ $(git -C "$root" rev-parse HEAD) == 7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc ]]
git -C "$root" diff --quiet HEAD -- tooling
grep -Fxq b83202be73e930050e00de0f1b4d9ec46c0391bf "$PS5_PAYLOAD_SDK/.ps5-sdk-revision"
[[ $(git -C "$FGNG_SOURCE" rev-parse HEAD) == 818e3108fc49ed38324f4fdb3623a7db08ff30a0 ]]
git -C "$FGNG_SOURCE" diff --ignore-cr-at-eol --quiet HEAD -- gpu common
mkdir -p "$(dirname "$2")"
mkdir -- "$2"
out=$(realpath "$2")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export OF_SDK72=1 OF_COMPACT65=1 OF_NATIVE_LAB=64 OF_HDR_PACKS="$tmp"
unset OF_SCENE68 OF_TILED71
FGNG_SHADER_KIT="$OF_NGP_KIT" bash "$native/convert55.sh" "$tmp"
python3 -B "$native/embed.py" "$OF_NGP_KIT" "$tmp"
cc=(sh "$root/tooling/prospero-clang18" -O2 -ffunction-sections -fdata-sections -std=c99 -Wall -Wextra -Werror)
if [[ ${OF_COMPARE74:-0} == 1 ]]; then cc+=(-DLAB_COMPARE74); fi
for source in "$native"/{runtime66,recorder}.c "$FGNG_SOURCE"/gpu/{ng_graph,ng_gpu_words}.c "$sdk"/{agc,agc_source}.c "$sdk/../src/frame_source.c"; do
    unit=$(basename "$source" .c)
    "${cc[@]}" -DLAB_AGC_V3 -DLAB_AGC_BARRIERS -DLAB_SDK72 -I"$sdk/include" -I"$sdk/../include" -I"$native" \
        -I"$FGNG_SOURCE/gpu" -I"$tmp" -c "$source" -o "$tmp/$unit.o"
done
mkdir -p "$out/include/openframe" "$out/lib"
cp "$sdk/../LICENSE" "$out/LICENSE-MIT"
cp "$sdk/include/openframe/"{agc,agc_source}.h "$sdk/../include/openframe/openframe.h" "$out/include/openframe/"
cp "$native/COPYING" "$sdk/README.md" "$sdk/example.c" "$sdk/source_example.c" "$out/"
llvm-ar rcsD "$out/lib/libopenframe_source.a" "$tmp/frame_source.o"
llvm-ar rcsD "$out/lib/libopenframe_agc.a" "$tmp"/{runtime66,recorder,ng_graph,ng_gpu_words,agc,agc_source}.o
llvm-nm -u "$out/lib/libopenframe_agc.a" > "$tmp/imports"
if grep -Ei ' U (vk|radv_|aco_|viewer_|sceVideoOut)' "$tmp/imports"; then exit 1; fi
"${cc[@]}" -I"$out/include" -c "$out/example.c" -o "$tmp/example.o"
"${cc[@]}" -I"$out/include" -c "$out/source_example.c" -o "$tmp/source_example.o"
"$PS5_PAYLOAD_SDK/bin/prospero-lld" -r "$tmp/source_example.o" "$out/lib/libopenframe_agc.a" \
    "$out/lib/libopenframe_source.a" -o "$tmp/consumer.o"
llvm-nm -u "$tmp/consumer.o" > "$tmp/consumer.imports"
if grep -E ' U of(66)?_' "$tmp/consumer.imports"; then exit 1; fi
cd "$out"
sha256sum COPYING README.md example.c source_example.c LICENSE-MIT include/openframe/*.h lib/*.a > SHA256SUMS
sha256sum -c SHA256SUMS
