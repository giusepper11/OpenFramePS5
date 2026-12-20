#!/usr/bin/env bash
# Cross-link the installed SDK and example. No target execution or viewer objects.
set -euo pipefail
: "${PS5_VULKAN:?Set PS5_VULKAN to the prepared checkout}"
sdk=${1:?Expected the installation prefix}
archive="$sdk/lib/libopenframe-fg.a"
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
export PS5_PAYLOAD_SDK="$PS5_VULKAN/.deps/native/ps5-payload-sdk"
sh "$PS5_VULKAN/tooling/prospero-clang18" -std=c99 -O2 -Wall -Wextra -Werror \
    -DOF_ENABLE_RADV -I"$sdk/include" -I"$PS5_VULKAN/.deps/native/radv-release/include" \
    -c "$sdk/examples/fg_vulkan.c" -o "$out/example.o"
ld.lld -r "$out/example.o" "$archive" -o "$out/consumer.o"
llvm-nm --undefined-only "$out/consumer.o" > "$out/undefined"
if grep -Ev ' U (memcpy|memset|memmove|memcmp|strcmp|calloc|free|__stack_chk_fail|__stack_chk_guard|__isfinitef)$' "$out/undefined"; then
    echo "Unexpected external dependency" >&2
    exit 1
fi
llvm-nm --defined-only --extern-only "$out/consumer.o" > "$out/defined"
for fn in budget peak create create_ex required record complete destroy pending_views create_layered required_layered record_layered; do
    grep -q " T of_fg_$fn$" "$out/defined"
done
if grep -Ev ' (of_fg_|of_embedded_|example_)' "$out/defined"; then exit 1; fi
sha256sum "$archive"
