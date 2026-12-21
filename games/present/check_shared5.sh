#!/usr/bin/env bash
set -euo pipefail
game=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
cc=("${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L
    -DLAB_HOST -DLAB_SHARED5 "$game/shared5.c" -pthread)
"${cc[@]}" -DBR_PRODUCER -o "$out/send"
cd "$out"
for route in 5 6; do
    flags=()
    if [[ $route == 6 ]]; then flags+=(-DBR_FILE_ONLY); fi
    "${cc[@]}" "${flags[@]}" "$game"/{test_shared5,producer,lab}.c -o receive
    timeout 50 ./send &
    pid=$!
    sleep .2
    if ! timeout 15 ./receive "$route"; then
        wait "$pid" || true
        exit 1
    fi
    wait "$pid"
    test ! -e surface5b-pages
done
