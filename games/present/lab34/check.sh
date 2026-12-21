#!/usr/bin/env bash
set -euo pipefail
: "${OF_REPLAY_DIR:?set the private Lab 32 input directory}"
here=$(cd "$(dirname "$0")" && pwd)
radv="$here/../../../src/radv"
out=${1:?pass the Lab 34 build directory}
test -s "$out/ngp_private.h"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DLAB_HOST -DLAB_FLOW14 -D_POSIX_C_SOURCE=200809L
    -DLAB_INTEGRATED16 -I"$out" -I"$radv" -I"${VULKAN_INCLUDE:-/usr/include}")
"${cc[@]}" "$here/test_owner.c" -o "$out/test-owner"
"$out/test-owner"
sources=("$here"/{channel,session,hud,test_provider}.c "$here/../ngp.c" "$radv/pass.c")
"${cc[@]}" -DLAB34_LOCAL "$here/main.c" "${sources[@]}" \
    -l:libvulkan.so.1 -o "$out/test-provider"
"${cc[@]}" "$here/main.c" "${sources[@]}" -l:libvulkan.so.1 -o "$out/test-control"
"${cc[@]}" "$here/test_stream.c" "${sources[@]}" -l:libvulkan.so.1 -o "$out/test-stream"
unset TEST_CLIP TEST_MISMATCH
rc=0
report=$("$out/test-control") || rc=$?
test "$rc" = 2
grep -F 'path=control flow=33 requested_factor=2 attempts=501 pairs=0 reason=no-offer' <<< "$report"
rc=0
TEST_MISMATCH=1 "$out/test-provider" || rc=$?
test "$rc" = 1
rc=0
"$out/test-provider" || rc=$?
test "$rc" = 2
for i in 0 1; do
    TEST_CLIP="$OF_REPLAY_DIR/clip$i.bgra" "$out/test-provider"
    TEST_CLIP="$OF_REPLAY_DIR/clip$i.bgra" "$out/test-stream"
done
