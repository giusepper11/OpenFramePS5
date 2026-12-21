#!/usr/bin/env bash
set -euo pipefail
root=$(realpath "${1:?PS5_Vulkan checkout}")
out=$(realpath -m "${2:?new output directory}")
game=$(realpath "$(dirname "$0")/..")
sdk="$root/.deps/native/ps5-payload-sdk"
driver="$root/.deps/native/radv-release"
export PS5_PAYLOAD_SDK="$sdk"
mkdir "$out"
bash "$game/shader.sh" "$out" --linear-source
cc=("$sdk/bin/prospero-clang" -std=c99 -O2 -Wall -Wextra -Werror
    -DLAB_BRIDGE -DLAB_SHARED5 -DLAB_GPU7 -DBR_PRODUCER
    -I"$game" -I"$game/../../src/radv" -I"$driver/include" -I"$out")
for file in "$game"/{gpu,shared5,lab7/preflight}.c "$game/../../src/radv/pass.c"; do
    "${cc[@]}" -c "$file" -o "$out/$(basename "$file" .c).o"
done
# Only link declarations. The SDK payload runtime loads system SPRX modules.
for lib in Agc AgcDriver; do
    stub=agc_canary_link_stub
    if [[ $lib == AgcDriver ]]; then stub=agc_driver_canary_link_stub; fi
    "$sdk/bin/prospero-clang" -std=c11 -fPIC -c "$root/vendor/ps5/sdk/stubs/$stub.c" -o "$out/$lib.o"
    "$sdk/bin/prospero-lld" --shared -soname "libSce$lib.sprx" "$out/$lib.o" -o "$out/$lib.so"
done
source "$root/tools/radv-link.sh"
radv_link_recipe "$root" "$sdk" "$driver/lib/libvulkan_radeon.ps5.a"
flags=()
for f in "${radv_link_flags[@]}" "${radv_link_inputs[@]}"; do flags+=("-Wl,$f"); done
for main in preflight shared5; do
    link() {
        "$sdk/bin/prospero-clang" -nodefaultlibs "$out"/{gpu,pass}.o "$out/$main.o" \
            "${flags[@]}" "$out"/Agc*.so -lSceVideoOut -lc -lkernel_web -lSceLibcInternal -lSceNet \
            -Wl,--strip-debug "$@" -o "$out/$main.elf"
    }
    link
    llvm-nm -u "$out/$main.elf" | awk '
        $1=="w" && $2 ~ /^(annotate|ctx|radv|rmv|rra|sqtt|threaded|utrace|vk|wsi)_[A-Za-z0-9_]+$/ {
            print "--defsym=" $2 "=0"
        }' > "$out/$main.rsp"
    link "-Wl,@$out/$main.rsp"
    llvm-nm -u "$out/$main.elf" > "$out/$main.imports"
    if grep ' w ' "$out/$main.imports"; then exit 1; fi
    sha256sum "$out/$main.elf"
done
