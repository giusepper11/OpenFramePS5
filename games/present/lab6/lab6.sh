#!/usr/bin/env bash
# Usage: bash lab6.sh /path/to/OpenFramePS5 /path/to/new-dir
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$(realpath "$1")
dst=$(realpath -m "$2")
mkdir "$dst"
mkdir -p "$dst/tree/games" "$dst/tree/tests"
cp -r "$src"/games/{present,sponza,hangar,display_pattern.h} "$dst/tree/games/"
cp -r "$src/tests/ps5" "$dst/tree/tests/"
cp -r "$src"/{tools,src,include,LICENSE} "$dst/tree/"
variant=()
if [[ ${LAB6_IMPORT:-0} == 1 ]]; then variant+=(--import); fi
python3 "$here/prepare.py" "$dst/tree" "${variant[@]}"
cd "$dst/tree"
bash games/present/check_shared5.sh
if [[ ${LAB6_CONSOLE:-0} == 1 ]]; then
    : "${PS5_PAYLOAD_SDK:?}" "${PS5_VULKAN:?}" "${OF_NGP_KIT:?}" "${SCENE_BIN:?}" "${CREDITS_DIR:?}"
    "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c99 -O2 -Wall -Wextra -Werror -DBR_PRODUCER games/present/shared5.c -o "$dst/Surface6Producer.elf"
    OF_SURFACE4=0 OF_SURFACE5=1 bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$dst/viewer"
fi
