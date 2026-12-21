#!/usr/bin/env bash
set -euo pipefail
: "${OF_REPLAY_DIR:?set the private Lab 32 input directory}"
here=$(cd "$(dirname "$0")" && pwd)
radv="$here/../../../src/radv"
out=${1:?pass the Lab 34 build directory}
test -s "$out/ngp_private.h"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DLAB_HOST -DLAB_FLOW14
    -DLAB_INTEGRATED16 -I"$out" -I"$radv" -I"${VULKAN_INCLUDE:-/usr/include}")
"${cc[@]}" "$here/test_owner.c" -o "$out/test-owner"
"$out/test-owner"
"${cc[@]}" "$here/main.c" "$here/hud.c" "$here/test_provider.c" "$here/../ngp.c" "$radv/pass.c" \
    -l:libvulkan.so.1 -o "$out/test-provider"
unset TEST_CLIP TEST_MISMATCH
rc=0
TEST_MISMATCH=1 "$out/test-provider" || rc=$?
test "$rc" = 1
rc=0
"$out/test-provider" || rc=$?
test "$rc" = 2
for i in 0 1; do
    TEST_CLIP="$OF_REPLAY_DIR/clip$i.bgra" "$out/test-provider"
done
