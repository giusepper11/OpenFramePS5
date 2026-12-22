#!/usr/bin/env bash
set -euo pipefail
: "${OF_NGP_KIT:?set the private kit path}"
export LAB_SCENE=$(realpath "${1:?pass the Hangar scene.bin}")
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$here/../../..")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
mkdir -p "$out/games"
cp -r "$here/.." "$out/games/present"
variable=0
live=0
if [[ ${2:-} == --bench40 || ${2:-} == --bench41 ]]; then
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -I"$root/include" -I"$root/src/radv" \
        -I"${VULKAN_INCLUDE:-/usr/include}" "$here/../ogm/test_ogm.c" -o "$out/test-ogm"
    "$out/test-ogm"
    if [[ $2 == --bench41 ]]; then
        live=1
        set -- "$1" --bench29
    else
        export OF_SURFACE40=1
        set -- "$1" --bench33
    fi
fi
if [[ ${2:-} == --bench33 ]]; then
    export OF_SURFACE33=1
    set -- "$1" --bench32
fi
if [[ ${2:-} == --bench32 ]]; then
    export OF_SURFACE32=1
    export OF_CLIP0="${OF_REPLAY_DIR:?use an absolute replay directory}/clip0.bgra"
    export OF_CLIP1="$OF_REPLAY_DIR/clip1.bgra"
    set -- "$1" --bench31
fi
if [[ ${2:-} == --bench31 ]]; then
    export OF_SURFACE31=1
    set -- "$1" --bench30
fi
if [[ ${2:-} == --bench30 ]]; then
    variable=1
    set -- "$1" --bench29
fi
multi=0
if [[ ${2:-} == --bench2[678] ]]; then
    multi=${2#--bench}
    set -- "$1" --bench17
fi
extra=()
variant=()
source "$here/../native_graph/options.sh"
pages=surface6-pages
renderer=hangar
scene_flags=(-DSP_HANGAR)
if [[ ${2:-} == --bench1[0-9] || ${2:-} == --bench2[0359] ]]; then
    variant=(-DLAB_GPU7 -DLAB_DUAL7 -DLAB_RENDERER8 -DLAB7_SMOKE -DLAB_BENCH9 -DLAB_LATENCY10)
    if [[ $2 == --bench1[456789] || $2 == --bench2[0359] ]]; then variant+=(-DLAB_FLOW14); export OF_SURFACE14=1; fi
    if [[ $2 == --bench1[789] || $2 == --bench2[0359] ]]; then
        variant+=(-DLAB_PORTABLE17)
        if ((multi)); then variant+=(-DLAB_MULTI26); fi
        if ((multi>=27)); then variant+=(-DLAB_REFERENCE27); fi
        if ((multi==28)); then variant+=(-DLAB_X2_28); export OF_SURFACE28=1; fi
        if [[ $2 == --bench1[89] || $2 == --bench2[0359] ]]; then variant+=(-DLAB_API18); fi
        if [[ $2 == --bench19 || $2 == --bench2[0359] ]]; then variant+=(-DLAB_GPU19); fi
        if [[ $2 == --bench2[0359] ]]; then variant+=(-DLAB_GEN20); fi
        if ((variable)); then variant+=(-DLAB_VARIABLE30); fi
        if [[ ${OF_SURFACE31:-0} == 1 ]]; then variant+=(-DLAB_UHD31); fi
        if [[ ${OF_SURFACE32:-0} == 1 ]]; then variant+=(-DLAB_REPLAY32); fi
        if [[ ${OF_SURFACE33:-0} == 1 ]]; then variant+=(-DLAB_VISUAL33); fi
        if [[ ${OF_SURFACE40:-0} == 1 ]]; then variant+=(-DLAB_OGM40); fi
        if [[ $2 == --bench29 ]]; then variant+=(-DLAB_DEADLINE29); fi
        if ((live)); then variant+=(-DLAB_LIVE41); fi
        if [[ $2 == --bench25 ]]; then variant+=(-DLAB_DISPLAY25); export OF_SURFACE25=1; fi
        if [[ $2 == --bench23 ]]; then
            variant+=(-DLAB_CAPTURE23)
            extra=("$root"/games/drift-gate/{game,live}.c)
            ln -s "$root/games/drift-gate" "$out/games/drift-gate"
        fi
        renderer=sponza
        scene_flags=()
    fi
    if [[ $2 == --bench1[6789] || $2 == --bench2[0359] ]]; then
        variant+=(-DLAB_INTEGRATED16 -DLAB_RECOVERY13 -DLAB_ADAPTIVE11 -DLAB_GUARD12)
    fi
    if [[ $2 == --bench15 ]]; then variant+=(-DLAB_QUALITY15); fi
    if [[ $2 == --bench1[12] ]]; then variant+=(-DLAB_ADAPTIVE11); fi
    if [[ $2 == --bench13 ]]; then variant+=(-DLAB_RECOVERY13); fi
    if [[ $2 == --bench12 ]]; then variant+=(-DLAB_GUARD12); fi
elif [[ ${2:-} == --bench9 ]]; then
    variant=(-DLAB_GPU7 -DLAB_DUAL7 -DLAB_RENDERER8 -DLAB7_SMOKE -DLAB_BENCH9)
elif [[ ${2:-} == --hangar8 ]]; then
    variant=(-DLAB_GPU7 -DLAB_DUAL7 -DLAB_RENDERER8 -DLAB7_SMOKE)
elif [[ ${2:-} == --dual7 ]]; then
    variant=(-DLAB_GPU7 -DLAB_DUAL7)
elif [[ ${2:-} == --gpu7 || ${2:-} == --gpu7-long ]]; then
    variant=(-DLAB_GPU7)
    if [[ $2 == --gpu7 ]]; then variant+=(-DLAB7_SMOKE); fi
    pages=surface7-pages
else
    python3 "$here/prepare.py" "$out" --import --smoke
fi
cd "$out"
ln -s "$root/games/sponza" games/sponza
ln -s "$root/games/display_pattern.h" games/display_pattern.h
game=$out/games/present
cp "$here/test_import.c" "$game/"
graph="$game/ngp.c"
if [[ ${OF_AGC14:-0} == 1 ]]; then
    [[ ${2:-} == --bench14 && -z ${OF_HDR_PACKS:-} ]] || exit 2
    [[ $(git -C "${FGNG_SOURCE:?}" rev-parse HEAD) == 818e3108fc49ed38324f4fdb3623a7db08ff30a0 ]] || exit 2
    graph="$game/native_graph/hybrid.c"
    variant+=("${agc_flags[@]}")
    variant+=(-DLAB_AGC14 -I"$FGNG_SOURCE/gpu" -I"${PS5_PLATFORM_INCLUDE:?}")
    extra+=("$game/native_graph"/{recorder,hybrid_mock}.c "$FGNG_SOURCE/gpu"/{ng_graph,ng_gpu_words}.c)
fi
bash "$game/shader.sh" "$out" --viewer
if [[ ${OF_AGC14:-0} == 1 ]]; then
    python3 -B "$game/native_graph/embed.py" "$OF_NGP_KIT" "$out"
fi
bash "$root/games/$renderer/shaders.sh" "$out"
if [[ ${2:-} == --dual7 || ${2:-} == --hangar8 || ${2:-} == --bench9 || ${2:-} == --bench1[0-9] || ${2:-} == --bench2[0359] ]]; then
    mkdir source
    route=8
    if [[ $2 == --bench* ]]; then route=${2#--bench}; fi
    if ((variable)); then route=30; fi
    if ((multi)); then route=$multi; fi
    if [[ $2 == --dual7 ]]; then
        route=7
        bash "$game/shader.sh" "$out/source" --linear-source
    fi
    "${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -DLAB_HOST \
        -DLAB_SHARED5 "${variant[@]}" -DLAB_VIEWER "${scene_flags[@]}" -DOF_ENABLE_RADV -DSP_IMPORT_TEST \
        -DLAB_BRIDGE -DLAB_NGP -I"$root/src/radv" -I"$root/include" -I"$out" -I"$out/source" \
        -I"${VULKAN_INCLUDE:-/usr/include}" "$game"/{lab,gpu,viewer,test_import,lab7/dual}.c "$graph" \
        "$root"/games/sponza/{camera,render,scene}.c "$root/src/radv/pass.c" \
        -pthread -l:libvulkan.so.1 -lm "${extra[@]}" -o receive
    timeout 900 ./receive "$route" 1 >frames
    sha256sum frames
    if [[ ${OF_AGC14:-0} == 1 ]]; then
        echo "PASS Vulkan Hangar with simulated AGC submissions and synthetic midpoints"
    else
        echo "PASS dual Vulkan route=$route import=1"
    fi
    exit 0
fi
common=(-std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -DLAB_HOST
    -DLAB_SHARED5 "${variant[@]}" "$game/shared5.c")
if [[ $pages == surface7-pages ]]; then
    mkdir source
    bash "$game/shader.sh" "$out/source" --linear-source
    "${CC:-cc}" "${common[@]}" -DBR_PRODUCER -DLAB_BRIDGE -I"$root/src/radv" \
        -I"$out/source" -I"${VULKAN_INCLUDE:-/usr/include}" "$game/gpu.c" \
        "$root/src/radv/pass.c" -pthread -l:libvulkan.so.1 -o send
else
    "${CC:-cc}" "${common[@]}" -DBR_PRODUCER -o send
fi
common+=(-DLAB_VIEWER -DSP_HANGAR)
for route in 5 6; do
    options=()
    if [[ $route == 6 ]]; then options+=(-DBR_FILE_ONLY); fi
    "${CC:-cc}" "${common[@]}" "${options[@]}" -DOF_ENABLE_RADV -DSP_IMPORT_TEST -DLAB_BRIDGE -DLAB_NGP \
        -I"$root/src/radv" -I"$root/include" -I"$out" -I"${VULKAN_INCLUDE:-/usr/include}" \
        "$game"/{lab,gpu,viewer,ngp,test_import}.c "$root"/games/sponza/{camera,render,scene}.c \
        "$root/src/radv/pass.c" -pthread -l:libvulkan.so.1 -lm -o receive
    for direct in 0 1; do
        limit=240
        if [[ ${2:-} == --gpu7-long ]]; then
            if [[ $direct == 0 || $route == 6 ]]; then continue; fi
            limit=900
        fi
        timeout "$limit" ./send &
        pid=$!
        if ! timeout "$limit" ./receive "$route" "$direct" >frames; then
            wait "$pid" || true
            exit 1
        fi
        wait "$pid"
        test ! -e "$pages"
        sha256sum frames
        if [[ -f baseline ]]; then cmp baseline frames; else mv frames baseline; fi
        echo "PASS route=$route import=$direct"
    done
done
