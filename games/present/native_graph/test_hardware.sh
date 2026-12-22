#!/usr/bin/env bash
set -euo pipefail
: "${FGNG_SOURCE:?set the pinned FGNG checkout}" "${PS5_PLATFORM_INCLUDE:?set the platform include directory}"
: "${NGP_PACK:?set the private pack}"
test "$(git -C "$FGNG_SOURCE" rev-parse HEAD)" = 818e3108fc49ed38324f4fdb3623a7db08ff30a0
dir=$(cd "$(dirname "$0")" && pwd)
out=${1:?pass an output directory}
mkdir -p "$out"
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -DNATIVE_GRAPH_HOST_TEST \
    -I"$FGNG_SOURCE/gpu" -I"$dir" -I"$PS5_PLATFORM_INCLUDE" \
    "$dir/hardware.c" "$dir/recorder.c" "$dir/test_platform.c" \
    "$FGNG_SOURCE/gpu/ng_graph.c" "$FGNG_SOURCE/gpu/ng_gpu_words.c" -o "$out/test-hardware"
echo 'Host platform simulation: GPU results and flip confirmations are faked.'
export NATIVE_FG_EVIDENCE="$out/evidence.ppm"
"$out/test-hardware"
test -s "$NATIVE_FG_EVIDENCE"
if [[ -n ${OF_HDR_PACKS:-} ]]; then
    status=0
    NATIVE_MOCK_FAIL=format NGP_PACK="$OF_HDR_PACKS/33/lsfg4-fp16.ngp" \
        "$out/test-hardware" > "$out/format.log" || status=$?
    [[ $status == 1 ]]
    grep -Fq 'FAIL stage=validate graph' "$out/format.log"
fi
if NATIVE_MOCK_FAIL=submit "$out/test-hardware"; then
    echo 'Expected simulated submission failure' >&2; exit 1
fi
if NATIVE_MOCK_FAIL=gpu-timeout "$out/test-hardware"; then
    echo 'Expected simulated GPU timeout' >&2; exit 1
fi
if NATIVE_MOCK_FAIL=flip "$out/test-hardware"; then
    echo 'Expected simulated flip timeout' >&2; exit 1
fi
if NATIVE_MOCK_FAIL=late "$out/test-hardware"; then
    echo 'Expected simulated frame pacing failure' >&2; exit 1
fi
