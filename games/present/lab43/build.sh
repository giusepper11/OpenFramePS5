#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?pass a fresh private directory}
mkdir "$out"
cc="${PS5_PAYLOAD_SDK:?set the payload SDK path}/bin/prospero-clang"
flags=(-std=c99 -O2 -Wall -Wextra -Werror)
"$cc" "${flags[@]}" -c "$here/surface.c" -o "$out/surface.o"
"${AR:-ar}" rcs "$out/libsurface43.a" "$out/surface.o"
"$cc" "${flags[@]}" "$here/main.c" "$here/target.c" "$out/libsurface43.a" \
    -lSceSystemService -o "$out/OpenFrame43.elf"
sha256sum "$out/OpenFrame43.elf" "$out/libsurface43.a"
