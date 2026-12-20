#!/usr/bin/env bash
# Host only. Select a single software Vulkan ICD via VK_DRIVER_FILES.
set -euo pipefail
cd "$(dirname "$0")/../.."
out="${OUT:-build/test-present}"
mkdir -p "$out"
"${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.1 --vn of_present \
    --source-entrypoint main -e CS -o "$out/of_present.h" src/radv/present.comp
"${CC:-cc}" -std=c99 -O2 -Werror -Wall -Wextra -Isrc/radv -Igames/sponza -I"$out" \
    tests/ps5/test_present.c src/radv/{pass,present}.c games/sponza/compare.c \
    -l:libvulkan.so.1 -lm -o "$out/test_present"
"$out/test_present"
