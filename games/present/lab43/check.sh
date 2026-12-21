#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$here/../../..")
out=${1:?pass the Lab 43 output directory}
kit=${2:?pass the Lab 42 build directory}
: "${OF_REPLAY_DIR:?set the Lab 32 replay directory}"
test -s "$kit/ngp_private.h"
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L
    -DLAB_HOST -DLAB_RAGE42 -DLAB_SHARED43 -DLAB_FLOW14 -DLAB_INTEGRATED16
    -I"$kit" -I"$root/include" -I"$root/src/radv" -I"${VULKAN_INCLUDE:-/usr/include}")
sources=("$here"/{surface,test_stage}.c "$here"/../lab34/{channel,session,hud,test_provider}.c
         "$here/../lab42/rage.c" "$here/../ngp.c" "$root/src/radv/pass.c" -l:libvulkan.so.1)
"${cc[@]}" -DMOCK_TITLE "$here"/{main,surface,target,test_probe}.c -o "$out/test-probe"
"${cc[@]}" "$here"/{test_probe,surface}.c -o "$out/test-publish"
"${cc[@]}" "$here/../lab42/test_rage.c" "${sources[@]}" -o "$out/test-stage"
unset TEST_CLIP TEST_MISMATCH
rc=0
TEST_MISMATCH=1 "$out/test-probe" || rc=$?
test "$rc" = 1
rc=0
report=$("$out/test-probe") || rc=$?
test "$rc" = 2
grep -F 'synthetic=2 attempts=501 offered=0 frames=0 generated=0 reason=no-offer' <<< "$report"
"$out/test-publish" "$out/test-probe" | grep -F 'offered=1 frames=2 generated=0 reason=received exit=0'
for i in 0 1; do
    TEST_CLIP="$OF_REPLAY_DIR/clip$i.bgra" "$out/test-stage"
done
TEST_CLIP="$OF_REPLAY_DIR/clip0.bgra" "$out/test-stage" stale
