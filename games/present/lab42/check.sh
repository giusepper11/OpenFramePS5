#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
lab="$here/../lab34"
root=$(realpath "$here/../../..")
out=${1:?pass the Lab 42 build directory}
: "${OF_REPLAY_DIR:?set the private Lab 32 input directory}"
test -s "$out/ngp_private.h"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L
    -DLAB_HOST -DLAB_RAGE42 -DLAB_FLOW14 -DLAB_INTEGRATED16
    -I"$out" -I"$root/include" -I"$root/src/radv" -I"${VULKAN_INCLUDE:-/usr/include}")
sources=("$lab"/{channel,session,hud,test_provider}.c "$here/rage.c" "$here/../ngp.c"
         "$root/src/radv/pass.c" -l:libvulkan.so.1)
"${cc[@]}" "$lab/main.c" "${sources[@]}" -o "$out/test-control"
"${cc[@]}" "$here/test_rage.c" "${sources[@]}" -o "$out/test-rage"
unset TEST_MISMATCH TEST_CLIP
rc=0
TEST_MISMATCH=1 "$out/test-control" || rc=$?
test "$rc" = 1
rc=0
report=$("$out/test-control") || rc=$?
test "$rc" = 2
grep -F 'lab=42 target=PPSA01547 path=ogm-image flow=33 requested_factor=2 attempts=501 pairs=0 reason=no-offer' <<< "$report"
for i in 0 1; do
    TEST_CLIP="$OF_REPLAY_DIR/clip$i.bgra" "$out/test-rage"
done
TEST_CLIP="$OF_REPLAY_DIR/clip0.bgra" "$out/test-rage" stale
