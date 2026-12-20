#!/usr/bin/env bash
# Build a local-only Sponza homebrew image using the checked RADV toolchain.
set -euo pipefail
if [[ $# != 6 ]]; then
    echo "usage: bash games/sponza/package.sh PS5_Vulkan SCENE_BIN SPONZA_NEW_DIR NEW_OUTPUT_DIR INVENTORY_H AMD_TREE" >&2
    exit 2
fi
tools=$(realpath "$(dirname "$0")/../../tests/ps5")
[[ -s "$2" && -s "$3/credits_license.txt" ]] || { echo "Missing scene or credits" >&2; exit 2; }
mkdir -p "$(dirname "$4")"
mkdir "$4"
bash "$tools/link.sh" "$1" --sponza "$4/link" "$5" "$6"
bash "$tools/stage.sh" "$1" "$4/link" "$3" "$4/stage" --sponza "$2"
bash "$tools/image.sh" "$4/stage" --sponza
