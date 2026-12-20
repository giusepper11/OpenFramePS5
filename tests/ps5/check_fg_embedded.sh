#!/usr/bin/env bash
# Linux synthetic Vulkan check. Select a software ICD with VK_ICD_FILENAMES.
set -euo pipefail
if [[ $# != 1 || ! -s $1/lib/libopenframe-fg.a || ! -s $1/include/openframe/fg_vulkan.h ]]; then
    echo "usage: bash tests/ps5/check_fg_embedded.sh HOST_SDK_PREFIX" >&2
    exit 2
fi
out=${OUT:-build/fg-embedded/check}
mkdir -p "$out"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -O2 -DOF_ENABLE_RADV -I"$1/include" \
    tests/ps5/test_fg_embedded.c "$1/lib/libopenframe-fg.a" -l:libvulkan.so.1 -lm -o "$out/test_fg_embedded"
"$out/test_fg_embedded"
