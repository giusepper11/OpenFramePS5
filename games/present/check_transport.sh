#!/usr/bin/env bash
set -euo pipefail
game=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L
    -DLAB_HOST -DBR_CPU "$game/bridge.c")
"${cc[@]}" -DBR_PRODUCER -o "$out/send"
"${cc[@]}" "$game/test_transport.c" -o "$out/receive"
cd "$out"
mkdir isolated
for route in 1 2; do
    timeout 15 ./send &
    pid=$!
    sleep .2
    dir=.
    if [[ $route == 2 ]]; then dir=isolated; fi
    if ! (cd "$dir" && timeout 12 "$out/receive" "$route"); then
        kill "$pid" 2>/dev/null || true
        wait "$pid" || true
        exit 1
    fi
    wait "$pid"
    test ! -e surface4.pages
done
