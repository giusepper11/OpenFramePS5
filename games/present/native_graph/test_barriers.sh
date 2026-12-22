#!/usr/bin/env bash
set -euo pipefail
: "${FGNG_SOURCE:?set the pinned FGNG checkout}"
test "$(git -C "$FGNG_SOURCE" rev-parse HEAD)" = 818e3108fc49ed38324f4fdb3623a7db08ff30a0
if (( $# == 0 )); then
    echo "usage: test_barriers.sh SDR_PACK [SDR_PACK ...]" >&2
    exit 2
fi
dir=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DLAB_AGC_V3 -DLAB_AGC_BARRIERS \
    -I"$FGNG_SOURCE/gpu" -I"$dir" "$dir"/{test_barriers,recorder}.c \
    "$FGNG_SOURCE/gpu"/{ng_graph,ng_gpu_words}.c -o "$out/test-barriers"
for pack; do
    "$out/test-barriers" "$pack"
done
