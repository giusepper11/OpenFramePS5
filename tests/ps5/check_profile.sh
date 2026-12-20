#!/usr/bin/env bash
# Synthetic queries and fake memory handles. Requires Vulkan headers only.
set -euo pipefail
if [[ $# != 1 || ${1##*/} != inventory.h || ! -s $1 ]]; then
    echo "usage: bash tests/ps5/check_profile.sh INVENTORY_DIR/inventory.h" >&2
    exit 2
fi
d=${OUT:-build/profile/check}
mkdir -p "$d"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Isrc/radv tests/ps5/test_budget.c -o "$d/test_budget"
"$d/test_budget"
bash games/sponza/shaders.sh "$d"
cc=("${CC:-cc}" -std=c99 -Wall -Wextra -Werror -O2 -DSP_PROFILE -Isrc/radv)
"${cc[@]}" games/sponza/test_memory_profile.c -o "$d/test_memory_profile"
"$d/test_memory_profile"
"${cc[@]}" -DOF_ENABLE_RADV -I"$(dirname "$1")" -I"$d" -Iinclude games/sponza/test_profile.c \
    src/radv/{pass,temporal,generation,flow,layers,present}.c -lm -o "$d/test_profile"
"$d/test_profile"
echo "Synthetic pass timestamp checks passed"
