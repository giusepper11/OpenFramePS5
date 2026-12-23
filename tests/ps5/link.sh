#!/usr/bin/env bash
# Build the local diagnostic ELF. Keep all upstream tools and libraries external.
set -euo pipefail
profile=probe
case ${OF_RUNTIME67:-0} in
    0) ;;
    1) [[ ${OF_NATIVE_LAB:-56} == 64 && ${OF_COMPACT65:-0} == 1 ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_COMPACT65:-0} in
    0) ;;
    1) [[ ${OF_NATIVE_LAB:-56} == 64 ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_STRESS65:-0} in
    0) ;;
    1) [[ ${OF_NATIVE_LAB:-56} == 64 && ${OF_CAPTURE65:-0} == 0 ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_CAPTURE65:-0} in
    0) ;;
    1) [[ ${OF_NATIVE_LAB:-56} == 64 || ${OF_SURFACE63:-0} == 1 ]] || exit 2 ;;
    *) exit 2 ;;
esac
if [[ -n ${OF_COMPARE72:-} ]]; then
    [[ $OF_COMPARE72 == 1 && ${OF_SDK72:-0} == 1 && ${OF_SOAK72:-0} == 0 && $2 == --lab-hangar ]] || exit 2
fi
if [[ -n ${OF_SDK72:-} || -n ${OF_TILED71:-} || -n ${OF_SOAK72:-} ]]; then
    [[ ${OF_SDK72:-0} == 1 && ${OF_ASYNC69:-0} == 1 &&
       ${OF_SOAK72:-0} =~ ^[0-9]{1,4}$ && ${OF_TILED71:-1} == 1 ]] || exit 2
fi
if [[ -n ${OF_ASYNC69:-} ]]; then
    [[ $OF_ASYNC69 == 1 && ${OF_SCENE68:-0} == 1 ]] || exit 2
fi
if [[ -n ${OF_SCENE68:-} ]]; then
    [[ $OF_SCENE68 == 1 && ${OF_RUNTIME67:-0} == 1 && ${OF_CAPTURE65:-0} == 0 &&
       ${OF_STRESS65:-0} == 0 && ( $2 == --lab-hangar ||
       ( $2 == --lab-sponza && ${OF_LAB17_HANGAR_SLOT:-0} == 1 ) ) ]] || exit 2
fi
standalone=0
case ${OF_NATIVE_LAB:-56} in 60|64|73) standalone=1 ;; esac
case ${OF_NATIVE_LAB:-56} in
    56) ;;
    76) [[ $2 == --lab-hangar || $2 == --lab-sponza ]] || exit 2 ;;
    73) [[ $2 == --present && -z ${OF_SCENE68:-} ]] || exit 2 ;;
    64)
        [[ ( ${2:-} == --lab-hangar || -n ${OF_SCENE68:-} ) && -n ${OF_HDR_PACKS:-} && -n ${OF_NGP_KIT:-} &&
           -z ${OF_AUTO51:-} && ${OF_NATIVE56:-0} == 0 && ${OF_AGC14:-0} == 0 ]] || exit 2
        for key in ${!OF_SURFACE@}; do [[ ${!key} == 0 ]] || exit 2; done
        [[ $(git -C "${FGNG_SOURCE:?}" rev-parse HEAD) == 818e3108fc49ed38324f4fdb3623a7db08ff30a0 ]] || exit 2
        git -C "$FGNG_SOURCE" diff --ignore-cr-at-eol --quiet HEAD -- gpu
        ;;
    54) [[ ${OF_NATIVE56:-0} == 0 && ${OF_RECOVER54:-0} == 1 &&
            ${OF_AUTO51_TEST:-normal} == soak ]] || exit 2 ;;
    57|58|59|init59|61)
        [[ ${OF_NATIVE56:-0} == 1 && ${OF_RECOVER54:-0} == 1 ]] || exit 2 ;;
    60) [[ ${OF_NATIVE56:-0} == 1 && ${OF_RECOVER54:-0} == 1 &&
           -n ${OF_AUTO51:-} && ${OF_AUTO51_TEST:-normal} == normal ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_NATIVE56:-0} in
    0) ;;
    1) [[ ${OF_RECOVER54:-0} == 1 || ( ${OF_SURFACE15:-0} == 1 && ${OF_GRAPH50:-0} == 1 ) ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_RECOVER54:-0} in
    0) ;;
    1) [[ ${OF_CONT52:-0} == 1 ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_CONT52:-0} in
    0) ;;
    1) [[ -n ${OF_AUTO51:-} ]] || exit 2 ;;
    *) exit 2 ;;
esac
if [[ -n ${OF_AUTO51:-} ]]; then
    [[ -d $OF_AUTO51 && ${2:-} == --lab-hangar && ${OF_AGC_TILED:-0} == 0 ]] || exit 2
    export OF_AGC14=1 OF_AGC_V3=1 OF_AGC_BARRIERS=1 OF_SURFACE14=1 OF_GRAPH50=1 OF_LOAD49=1
    case ${OF_AUTO51_TEST:-normal} in
        normal|ramp|burst) ;;
        soak) case ${OF_NATIVE_LAB:-56} in 54|57|58|59|61) ;; *) exit 2 ;; esac ;;
        *) exit 2 ;;
    esac
elif [[ -n ${OF_AUTO51_TEST:-} ]]; then
    exit 2
fi
source "$(dirname "$0")/../../games/present/native_graph/options.sh"
case ${OF_GRAPH50:-0} in
    0) ;;
    1) [[ ${OF_AGC14:-0} == 1 && ${OF_AGC_V3:-0} == 1 && ${OF_AGC_BARRIERS:-0} == 1 &&
          ${OF_AGC_TILED:-0} == 0 ]] || exit 2 ;;
    *) exit 2 ;;
esac
case ${OF_LOAD49:-0} in
    0) ;;
    1)
        if [[ ${2:-} != --lab-hangar || ${OF_SURFACE14:-0} != 1 || ${OF_SURFACE15:-0} != 0 ||
              ${OF_AGC14:-0} != 1 || ${OF_AGC_V3:-0} != 1 || ${OF_AGC_BARRIERS:-0} != 1 ||
              ${OF_AGC_TILED:-0} != 0 ]]; then
            echo "Use Lab 14 Hangar with scheduled linear AGC V3 for OF_LOAD49=1" >&2
            exit 2
        fi
        ;;
    *) echo "Expected 0 or 1 for OF_LOAD49" >&2; exit 2 ;;
esac
if [[ ${OF_AGC14:-0} == 1 ]]; then
    [[ ${2:-} == --lab-hangar && -n ${OF_NGP_KIT:-} && -z ${OF_HDR_PACKS:-} ]] || exit 2
    if [[ ${OF_SURFACE15:-0} == 1 ]]; then
        [[ ${OF_AGC_V3:-0} == 1 && ${OF_AGC_BARRIERS:-0} == 1 && ${OF_AGC_TILED:-0} == 0 ]] || exit 2
    else
        [[ ${OF_SURFACE14:-0} == 1 ]] || exit 2
    fi
    for key in ${!OF_SURFACE@}; do [[ $key == OF_SURFACE14 || $key == OF_SURFACE15 || ${!key} == 0 ]] || exit 2; done
    [[ $(git -C "${FGNG_SOURCE:?set FGNG_SOURCE}" rev-parse HEAD) == 818e3108fc49ed38324f4fdb3623a7db08ff30a0 ]] || exit 2
    git -C "$FGNG_SOURCE" diff --ignore-cr-at-eol --quiet HEAD -- gpu
fi
if [[ $# == 3 && ( $2 == --present || $2 == --lab-hangar || $2 == --lab-sponza ) ]]; then
    profile=${2#--}
elif [[ $# == 5 && ( $2 == --sponza || $2 == --hangar ) ]]; then
    profile=${2#--}
elif [[ $# != 6 ]]; then
    echo "usage: bash tests/ps5/link.sh PS5_Vulkan MODULE_DIR EMPTY_OUTPUT_DIR FROZEN_RGBA FROZEN_FG AMD_TREE" >&2
    exit 2
fi
src=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$1")
out=$(realpath -m "$3")
sdk="$root/.deps/native/ps5-payload-sdk"
driver="$root/.deps/native/radv-release"
archive="$driver/lib/libvulkan_radeon.ps5.a"
native="$root/tooling/native"
mesa_revision=1ba9874f478657ccf6da72ce55f0260164cc0bd0
sdk_revision=b83202be73e930050e00de0f1b4d9ec46c0391bf
vk_revision=7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc

require_line() {
    grep -Fxq "$1" "$2" || { echo "Expected '$1' in $2" >&2; exit 1; }
}
if [[ $(git -C "$root" rev-parse HEAD) != "$vk_revision" ]] ||
   ! git -C "$root" diff --quiet HEAD -- tools tooling vendor; then
    echo "Use a clean PS5_Vulkan toolchain at $vk_revision" >&2
    exit 1
fi
require_line "$sdk_revision" "$sdk/.ps5-sdk-revision"
if [[ $standalone == 0 || -n ${OF_SCENE68:-} ]]; then
    require_line "revision: $mesa_revision" "$driver/PROVENANCE.txt"
    require_line "sdk: $sdk_revision" "$driver/PROVENANCE.txt"
    require_line "assertions: off" "$driver/PROVENANCE.txt"
    require_line "archive sha256: $(sha256sum "$archive" | cut -d' ' -f1)" "$driver/PROVENANCE.txt"
fi

mkdir -p "$out"
if [[ -n $(find "$out" -mindepth 1 -print -quit) ]]; then
    echo "Output directory must be empty" >&2
    exit 1
fi
export PS5_PAYLOAD_SDK="$sdk"
target_cc() { sh "$root/tooling/prospero-clang18" -O2 -ffunction-sections -fdata-sections "$@"; }
objects=()

build_probe() {
    modules=$(realpath "$2")
    node "$src/inventory.mjs" "$modules" "$out/inventory.h"
    python3 - "$4" "$out/frozen.h" "$5" <<'PY'
import hashlib, struct, sys
from pathlib import Path
with open(sys.argv[2], "w") as header:
    for name, path, digest in (
        ("frozen", sys.argv[1], "822c403644982e8e01ab630fd80b055cbe049577251ae81472bd3b0fa2fe538c"),
        ("frozen_fg", sys.argv[3], "c1fffe3f3c856c2fd0e3f88190f14412c1f0f66eac3943d0e33d655bb7610e64"),
    ):
        data = Path(path).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise SystemExit("Unexpected reference for " + name)
        print("static const uint32_t " + name + "[] = {", file=header)
        for offset in range(0, len(data), 64):
            chunk = data[offset:offset+64]
            print("".join(f"0x{x:08x}u," for x, in struct.iter_unpack("<I", chunk)), file=header)
        print("};", file=header)
PY
    amd=$(realpath "$6")
    shader=Kits/FidelityFX/framegeneration/fsr3/internal/shaders/ffx_opticalflow_compute_luminance_pyramid_pass.hlsl
    (cd "$amd" && grep -F "  $shader" "$src/../../cmake/fsr31.sha256" | sha256sum -c -)
    game="$src/../../games/drift-gate"
    install="$out/install"
    mkdir -p "$install/include/openframe" "$install/lib" "$install/share/OpenFrame"
    cp "$src/../../include/openframe/"*.h "$install/include/openframe/"
    cp "$src/../../LICENSE" "$src/../../docs/adapter.md" "$install/share/OpenFrame/"
    head -n 21 "$amd/$shader" > "$install/share/OpenFrame/FidelityFX.txt"
    for unit in app probe native readback reconstruction video; do
        target_cc -std=c99 -Wall -Wextra -Werror -I"$driver/include" -I"$out" -I"$src/../../src" -I"$src/../../include" -DOPENFRAME_VIDEO -DOF_ENABLE_RADV -I"$game" \
            -c "$src/$unit.c" -o "$out/$unit.o"
        objects+=("$out/$unit.o")
    done
    sdk_objects=()
    # The target math.h isfinite macro lists qualified generic associations.
    for unit in plan fsr31 validate; do
        target_cc -std=c99 -Wno-unreachable-code-generic-assoc -Wall -Wextra -Werror -I"$src/../../include" \
            -c "$src/../../src/$unit.c" -o "$out/$unit.o"
        sdk_objects+=("$out/$unit.o")
    done
    for unit in pass temporal flow generation playback session; do
        target_cc -std=c99 -Wall -Wextra -Werror -I"$driver/include" -I"$out" -I"$install/include" \
            -c "$src/../../src/radv/$unit.c" -o "$out/$unit.o"
        sdk_objects+=("$out/$unit.o")
    done
    llvm-ar rcsD "$install/lib/libopenframe-radv.a" "${sdk_objects[@]}"
    python3 "$src/verify_sdk.py" "$install" "$amd/$shader"
    # The external game has no access to SDK private include directories.
    for unit in game adapter; do
        target_cc -std=c99 -O2 -fno-math-errno -Wall -Wextra -Werror -I"$install/include" -I"$driver/include" \
            -c "$game/$unit.c" -o "$out/drift-$unit.o"
        objects+=("$out/drift-$unit.o")
    done
    objects+=("$install/lib/libopenframe-radv.a")
}

if [[ ${OF_NATIVE_LAB:-56} == 76 ]]; then
    game="$src/../../games/present"
    bash "$src/../../sdk/build.sh" "$root" "$out/sdk"
    FGNG_SHADER_KIT="$OF_NGP_KIT" bash "$game/native_graph/convert55.sh" "$out"
    flags=(-DLAB_VIEWER -DLAB_SCENE68 -DLAB_ASYNC69 -DLAB_TILED71 -DLAB_SCENE76 -I"$FGNG_SOURCE/gpu"
           -DSP_PS5 -DOF_ENABLE_RADV -I"$src/../../include" -I"$driver/include"
           -I"$src/../../src/radv" -I"$out/sdk/include" -I"$out")
    if [[ ${OF_SOURCE79:-0} == 1 ]]; then flags+=(-DLAB_SOURCE79); fi
    if [[ $profile == lab-hangar ]]; then flags+=(-DSP_HANGAR); fi
    for stage in vert frag; do
        "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.2 \
            --vn "sp_$stage" -o "$out/sp_$stage.h" "$game/../${profile#lab-}/${profile#lab-}.$stage"
    done
    objects=()
    for unit in app viewer camera scene render; do
        source_file="$game/../sponza/$unit.c"
        if [[ $unit == viewer || $unit == app ]]; then source_file="$game/$unit.c"; fi
        target_cc -std=c99 -Wall -Wextra -Werror -fno-math-errno "${flags[@]}" \
            -c "$source_file" -o "$out/$unit.o"
        objects+=("$out/$unit.o")
    done
    objects+=("$out/sdk/lib/libopenframe_agc.a" "$out/sdk/lib/libopenframe_source.a")
elif [[ ${OF_NATIVE_LAB:-56} == 73 ]]; then
    bash "$src/../../sdk/build.sh" "$root" "$out/sdk"
    compare_flags=()
    if [[ ${OF_PROFILE78:-0} == 1 ]]; then compare_flags+=(-DLAB_PROFILE78 -DLAB_VIDEO46); fi
    if [[ ${OF_COMPARE74:-0} == 1 ]]; then compare_flags+=(-DLAB_COMPARE74); fi
    if [[ ${OF_COMPARE75:-0} == 1 ]]; then
        [[ ${OF_COMPARE74:-0} == 0 ]] || exit 2
        compare_flags+=(-DLAB_COMPARE75)
    fi
    target_cc -std=c99 -Wall -Wextra -Werror -DLAB_SDR73 "${compare_flags[@]}" -I"$out/sdk/include" \
        -c "$src/../../games/present/app.c" -o "$out/app.o"
    objects=("$out/app.o" "$out/sdk/lib/libopenframe_agc.a")
elif [[ $standalone == 1 ]]; then
    game="$src/../../games/present"
    entry=("$game"/native_graph/{standalone60,init59}.c)
    if [[ $OF_NATIVE_LAB == 64 ]]; then
        entry=("$game/app.c")
        agc_flags=(-DLAB_HDR63 -DLAB_HDR64 -DLAB_VIDEO46 -DLAB_AGC_V2 -DLAB_AGC_V3 -DLAB_AGC_BARRIERS)
        if [[ ${OF_COMPACT65:-0} == 1 ]]; then agc_flags+=(-DLAB_COMPACT65); fi
        if [[ ${OF_STRESS65:-0} == 1 ]]; then agc_flags+=(-DLAB_STRESS65); fi
        if [[ ${OF_CAPTURE65:-0} == 1 ]]; then agc_flags+=(-DLAB_CAPTURE65); fi
    fi
    FGNG_SHADER_KIT="$OF_NGP_KIT" bash "$game/native_graph/convert55.sh" "$out"
    python3 -B "$game/native_graph/embed.py" "$OF_NGP_KIT" "$out"
    backend=("$game/native_graph/presenter56.c")
    if [[ ${OF_RUNTIME67:-0} == 1 ]]; then
        agc_flags+=(-DLAB_RUNTIME67)
        if [[ -n ${OF_SCENE68:-} ]]; then
            if [[ -n ${OF_ASYNC69:-} ]]; then agc_flags+=(-DLAB_ASYNC69); fi
            agc_flags+=(-DLAB_SCENE68 -DSP_PS5 -DOF_ENABLE_RADV -I"$src/../../include"
                        -I"$driver/include" -I"$src/../../src/radv")
            if [[ $profile == lab-hangar ]]; then agc_flags+=(-DSP_HANGAR); fi
        fi
        backend=("$game"/native_graph/{presenter67,runtime66}.c)
        if [[ -n ${OF_SDK72:-} ]]; then
            sdk72="$src/../../sdk"
            agc_flags+=(-DLAB_SDK72 -DLAB_SOAK72="${OF_SOAK72:-0}" -I"$sdk72/include" -I"$game/native_graph")
            if [[ -n ${OF_TILED71:-} ]]; then agc_flags+=(-DLAB_TILED71); fi
            if [[ -n ${OF_COMPARE72:-} ]]; then agc_flags+=(-DLAB_COMPARE72); fi
            backend+=("$sdk72/agc.c")
        fi
    fi
    for source_file in "${entry[@]}" "${backend[@]}" "$game/native_graph/recorder.c" \
                       "$FGNG_SOURCE"/gpu/{ng_graph,ng_gpu_words}.c; do
        unit=${source_file##*/}
        target_cc -std=c99 -Wall -Wextra -Werror -DLAB_BRIDGE -DLAB_IMPORT6 -DLAB_NGP \
            -DLAB_BATCH57 -DLAB_OVERLAP58 "${agc_flags[@]}" -I"$FGNG_SOURCE/gpu" \
            -I"$out" -c "$source_file" -o "$out/${unit%.c}.o"
        objects+=("$out/${unit%.c}.o")
    done
    if [[ ${OF_RUNTIME67:-0} == 1 ]]; then
        llvm-ar rcsD "$out/libopenframe-agc66.a" "$out"/{runtime66,recorder,ng_graph,ng_gpu_words}.o
        if [[ -n ${OF_SDK72:-} ]]; then
            llvm-ar rcsD "$out/libopenframe-agc66.a" "$out/agc.o"
            mkdir -p "$out/sdk/include/openframe" "$out/sdk/lib"
            cp "$out/libopenframe-agc66.a" "$out/sdk/lib/libopenframe_agc.a"
            cp "$sdk72/include/openframe/agc.h" "$out/sdk/include/openframe/"
            cp "$game/native_graph/COPYING" "$out/sdk/"
        fi
        cp "$game/native_graph/runtime66.h" "$out/"
        objects=("$out/app.o" "$out/presenter67.o" "$out/libopenframe-agc66.a")
        if [[ -n ${OF_SDK72:-} ]]; then objects[2]="$out/sdk/lib/libopenframe_agc.a"; fi
        if [[ -n ${OF_SCENE68:-} ]]; then
            standalone=0
            llvm-nm -u "$out/libopenframe-agc66.a" > "$out/runtime.imports"
            if grep -Ei ' U (vk|radv_|aco_)' "$out/runtime.imports"; then exit 1; fi
            scene_dir="$game/../${profile#lab-}"
            for stage in vert frag; do
                "${GLSLANG_VALIDATOR:-glslangValidator}" -V --target-env vulkan1.2 -DLAB_SCENE68 \
                    --vn "sp_$stage" -o "$out/sp_$stage.h" "$scene_dir/${profile#lab-}.$stage"
            done
            for unit in viewer camera scene render; do
                source_file="$game/../sponza/$unit.c"
                if [[ $unit == viewer ]]; then source_file="$game/viewer.c"; fi
                target_cc -std=c99 -Wall -Wextra -Werror -fno-math-errno -DLAB_VIEWER \
                    "${agc_flags[@]}" -I"$out" -c "$source_file" -o "$out/$unit.o"
                objects+=("$out/$unit.o")
            done
        fi
    fi
elif [[ $profile == present || $profile == lab-* ]]; then
    game="$src/../../games/present"
    if [[ ${OF_SURFACE17:-0} == 1 ]]; then
        [[ ${OF_SURFACE16:-0} == 0 && ( $profile == lab-sponza || $profile == lab-hangar ) ]] || exit 2
        OF_SURFACE16=1
    fi
    if [[ ${OF_SURFACE16:-0} == 1 ]]; then
        [[ ${OF_SURFACE14:-0} == 0 && ${OF_SURFACE15:-0} == 0 ]] || exit 2
        export OF_SURFACE14=1
    fi
    if [[ ${OF_SURFACE15:-0} == 1 ]]; then
        [[ ${OF_SURFACE14:-0} == 0 ]] || exit 2
        export OF_SURFACE14=1
    fi
    if [[ ${OF_SURFACE63:-0} == 1 ]]; then
        [[ $profile == lab-hangar && -n ${OF_NGP_KIT:-} && -n ${OF_HDR_PACKS:-} &&
           ${OF_AGC14:-0} == 0 && ${OF_NATIVE56:-0} == 0 ]] || exit 2
        for key in ${!OF_SURFACE@}; do
            [[ $key == OF_SURFACE63 || ${!key} == 0 ]] || exit 2
        done
        export OF_SURFACE14=1
    fi
    units=(app lab gpu producer pass)
    flags=()
    if [[ $profile == present ]]; then
        bash "$game/shader.sh" "$out"
    else
        bash "$game/shader.sh" "$out" --viewer
        bash "$game/../${profile#lab-}/shaders.sh" "$out"
        units+=(viewer camera scene render)
        flags=(-DSP_PS5 -DLAB_VIEWER -DOF_ENABLE_RADV -fno-math-errno -I"$src/../../include")
        if [[ $profile == lab-hangar ]]; then flags+=(-DSP_HANGAR); fi
        if [[ ${OF_LOAD49:-0} == 1 ]]; then flags+=(-DLAB_LOAD49); fi
        if [[ ${OF_GRAPH50:-0} == 1 ]]; then flags+=(-DLAB_GRAPH50); fi
        if [[ ${OF_NATIVE56:-0} == 1 ]]; then
            flags+=(-DLAB_NATIVE56)
            case ${OF_NATIVE_LAB:-56} in
                57) flags+=(-DLAB_BATCH57) ;;
                61) flags+=(-DLAB_BATCH57 -DLAB_GUARD61) ;;
                58|59) flags+=(-DLAB_BATCH57 -DLAB_OVERLAP58) ;;
                init59) flags+=(-DLAB_BATCH57 -DLAB_OVERLAP58 -DLAB_INIT59); units+=(init59) ;;
            esac
            if [[ ${OF_NATIVE_LAB:-56} == 59 ]]; then flags+=(-DLAB_LONG59); fi
            FGNG_SHADER_KIT="$OF_NGP_KIT" bash "$game/native_graph/convert55.sh" "$out"
        fi
        if [[ -n ${OF_AUTO51:-} ]]; then
            flags+=(-DLAB_AUTO51)
            if [[ ${OF_NATIVE_LAB:-56} == 54 ]]; then flags+=(-DLAB_SOLO54); fi
            if [[ ${OF_CONT52:-0} == 1 ]]; then flags+=(-DLAB_CONT52); fi
            if [[ ${OF_RECOVER54:-0} == 1 ]]; then flags+=(-DLAB_RECOVER54); fi
            case ${OF_AUTO51_TEST:-normal} in
                ramp) flags+=(-DLAB_RAMP51) ;;
                burst) flags+=(-DLAB_BURST51) ;;
                soak) flags+=(-DLAB_SOAK59) ;;
            esac
        fi
        if [[ -n ${OF_NGP_KIT:-} ]]; then units+=(ngp); flags+=(-DLAB_NGP); fi
    fi
    if [[ ${OF_SURFACE14:-0} == 1 ]]; then
        [[ ${OF_SURFACE10:-0} == 0 && ${OF_SURFACE11:-0} == 0 && ${OF_SURFACE12:-0} == 0 && ${OF_SURFACE13:-0} == 0 ]] || exit 2
        flags+=(-DLAB_FLOW14)
        if [[ -n ${OF_HDR_PACKS:-} ]]; then
            [[ $profile == lab-hangar && -n ${OF_NGP_KIT:-} ]] || exit 2
            flags+=(-DLAB_HDR_EXPERIMENT)
        fi
        if [[ ${OF_SURFACE17:-0} == 1 ]]; then flags+=(-DLAB_PORTABLE17); fi
        if [[ ${OF_SURFACE18:-0} == 1 ]]; then flags+=(-DLAB_API18); fi
        if [[ ${OF_SURFACE19:-0} == 1 ]]; then flags+=(-DLAB_GPU19); fi
        if [[ ${OF_SURFACE30:-0} == 1 ]]; then flags+=(-DLAB_VARIABLE30); fi
        if [[ ${OF_SURFACE31:-0} == 1 ]]; then flags+=(-DLAB_UHD31); fi
        if [[ ${OF_SURFACE32:-0} == 1 ]]; then flags+=(-DLAB_REPLAY32); fi
        if [[ ${OF_SURFACE33:-0} == 1 ]]; then flags+=(-DLAB_VISUAL33); fi
        if [[ ${OF_SURFACE40:-0} == 1 ]]; then flags+=(-DLAB_OGM40); fi
        if [[ ${OF_SURFACE41:-0} == 1 ]]; then flags+=(-DLAB_LIVE41); fi
        if [[ ${OF_SURFACE29:-0} == 1 ]]; then flags+=(-DLAB_DEADLINE29); fi
        if [[ ${OF_SURFACE20:-0} == 1 ]]; then flags+=(-DLAB_GEN20); fi
        if [[ ${OF_SURFACE28:-0} == 1 ]]; then flags+=(-DLAB_X2_28); fi
        if [[ ${OF_SURFACE27:-0} == 1 ]]; then flags+=(-DLAB_REFERENCE27); fi
        if [[ ${OF_SURFACE26:-0} == 1 ]]; then flags+=(-DLAB_MULTI26); fi
        if [[ ${OF_SURFACE25:-0} == 1 ]]; then flags+=(-DLAB_DISPLAY25); fi
        if [[ ${OF_SURFACE23:-0} == 1 ]]; then
            flags+=(-DLAB_CAPTURE23)
            units+=(game live)
        fi
        if [[ ${OF_SURFACE16:-0} == 1 ]]; then
            flags+=(-DLAB_INTEGRATED16 -DLAB_RECOVERY13 -DLAB_ADAPTIVE11 -DLAB_GUARD12)
        fi
        if [[ ${OF_SURFACE15:-0} == 1 ]]; then flags+=(-DLAB_QUALITY15); fi
        if [[ ${OF_SURFACE63:-0} != 1 ]]; then OF_SURFACE10=1; fi
    fi
    if [[ ${OF_SURFACE13:-0} == 1 ]]; then
        [[ ${OF_SURFACE10:-0} == 0 && ${OF_SURFACE11:-0} == 0 && ${OF_SURFACE12:-0} == 0 ]] || exit 2
        flags+=(-DLAB_RECOVERY13)
        OF_SURFACE10=1
    fi
    if [[ ${OF_SURFACE12:-0} == 1 ]]; then
        [[ ${OF_SURFACE11:-0} == 0 ]] || exit 2
        flags+=(-DLAB_GUARD12)
        OF_SURFACE11=1
    fi
    if [[ ${OF_SURFACE11:-0} == 1 ]]; then
        [[ ${OF_SURFACE10:-0} == 0 ]] || exit 2
        flags+=(-DLAB_ADAPTIVE11)
        OF_SURFACE10=1
    fi
    if [[ ${OF_SURFACE10:-0} == 1 ]]; then
        [[ ${OF_SURFACE9:-0} == 0 ]] || exit 2
        flags+=(-DLAB_LATENCY10)
        OF_SURFACE9=1
    fi
    if [[ ${OF_SURFACE9:-0} == 1 ]]; then
        [[ ${OF_SURFACE8:-0} == 0 ]] || exit 2
        flags+=(-DLAB_BENCH9)
        OF_SURFACE8=1
    fi
    if [[ ${OF_SURFACE8:-0} == 1 || ${OF_SURFACE7:-0} == 2 ]]; then
        [[ $profile == lab-hangar || ${OF_SURFACE17:-0} == 1 ]] || exit 2
        [[ -n ${OF_NGP_KIT:-} && ${OF_SURFACE4:-0} == 0 && ${OF_SURFACE5:-0} == 0 ]] || exit 2
        source_headers="$out/source"
        if [[ ${OF_SURFACE8:-0} == 1 ]]; then
            [[ ${OF_SURFACE7:-0} == 0 ]] || exit 2
            flags+=(-DLAB_RENDERER8)
            source_headers="$out"
        else
            mkdir "$source_headers"
            bash "$game/shader.sh" "$source_headers" --linear-source
        fi
        flags+=(-DLAB_BRIDGE -DLAB_SHARED5 -DLAB_GPU7 -DLAB_DUAL7)
        target_cc -std=c99 -Wall -Wextra -Werror "${flags[@]}" -I"$driver/include" -I"$src/../../src/radv" \
            -I"$source_headers" -c "$game/lab7/dual.c" -o "$out/dual.o"
        objects+=("$out/dual.o")
    elif [[ ${OF_SURFACE7:-0} == 1 ]]; then
        [[ $profile == lab-hangar && -n ${OF_NGP_KIT:-} && ${OF_SURFACE4:-0} == 0 && ${OF_SURFACE5:-0} == 0 ]] || exit 2
        units+=(shared5)
        flags+=(-DLAB_BRIDGE -DLAB_SHARED5 -DLAB_GPU7)
    elif [[ ${OF_SURFACE5:-0} == 1 ]]; then
        [[ $profile == lab-hangar && -n ${OF_NGP_KIT:-} && ${OF_SURFACE4:-0} == 0 ]] || exit 2
        units+=(shared5)
        flags+=(-DLAB_BRIDGE -DLAB_SHARED5)
    elif [[ ${OF_SURFACE4:-0} == 1 ]]; then
        [[ $profile == lab-hangar && -n ${OF_NGP_KIT:-} ]] || exit 2
        units+=(bridge)
        flags+=(-DLAB_BRIDGE)
    fi
    if [[ ${OF_SURFACE63:-0} == 1 ]]; then
        units=(app gpu pass ngp)
        flags+=(-DLAB_VIDEO46 -DLAB_HDR63)
        if [[ ${OF_CAPTURE65:-0} == 1 ]]; then flags+=(-DLAB_CAPTURE65); fi
    fi
    if [[ ${OF_SURFACE46:-0} == 1 ]]; then
        [[ $profile == lab-hangar && -z ${OF_NGP_KIT:-} && -z ${OF_HDR_PACKS:-} ]] || exit 2
        for key in ${!OF_SURFACE@}; do
            [[ $key == OF_SURFACE46 || ${!key} == 0 ]] || exit 2
        done
        units=(app)
        flags+=(-DLAB_VIDEO46)
    fi
    if [[ ${OF_AGC14:-0} == 1 ]]; then
        flags+=(-DLAB_AGC14 -I"$FGNG_SOURCE/gpu")
        flags+=("${agc_flags[@]}")
        units+=(recorder ng_graph ng_gpu_words)
        python3 -B "$game/native_graph/embed.py" "$OF_NGP_KIT" "$out"
    fi
    for unit in "${units[@]}"; do
        source_file="$game/$unit.c"
        if [[ ${OF_AGC14:-0} == 1 ]]; then
            case $unit in
                ngp)
                    if [[ ${OF_NATIVE56:-0} == 1 ]]; then continue; fi
                    source_file="$game/native_graph/hybrid.c" ;;
                gpu)
                    if [[ ${OF_NATIVE56:-0} == 1 ]]; then source_file="$game/native_graph/presenter56.c"; fi ;;
                recorder) source_file="$game/native_graph/recorder.c" ;;
                init59) source_file="$game/native_graph/init59.c" ;;
                ng_graph|ng_gpu_words) source_file="$FGNG_SOURCE/gpu/$unit.c" ;;
            esac
        fi
        if [[ $unit == pass ]]; then source_file="$src/../../src/radv/pass.c"; fi
        case $unit in camera|scene|render) source_file="$game/../sponza/$unit.c" ;; esac
        case $unit in game|live) source_file="$game/../drift-gate/$unit.c" ;; esac
        target_cc -std=c99 -Wall -Wextra -Werror "${flags[@]}" -I"$driver/include" -I"$src/../../src/radv" \
            -I"$out" -c "$source_file" -o "$out/$unit.o"
        if [[ ( $unit == gpu || $unit == init59 ) && ${OF_NATIVE56:-0} == 1 ]]; then
            report=presenter56.imports
            if [[ $unit == init59 ]]; then report=init59.imports; fi
            llvm-nm -u "$out/$unit.o" > "$out/$report"
            if grep -Ei ' (vk|radv)' "$out/$report"; then exit 1; fi
        fi
        objects+=("$out/$unit.o")
    done
elif [[ $profile != probe ]]; then
    game="$src/../../games/sponza"
    flags=()
    if [[ $profile == hangar ]]; then flags=(-DSP_HANGAR); fi
    case ${SP_BUDGET:-0} in
        0) ;;
        1) flags+=(-DSP_BUDGET) ;;
        2) [[ ${SP_PROFILE:-0} == 1 && ${SP_FP16:-0} == 1 ]] || {
               echo "Automatic budget run requires SP_PROFILE=1 SP_FP16=1" >&2; exit 2; }
           flags+=(-DSP_BUDGET -DSP_BUDGET_AUTORUN) ;;
        *) echo "SP_BUDGET must be 0, 1 or 2" >&2; exit 2 ;;
    esac
    case ${SP_PROFILE:-0} in
        0) ;;
        1) flags+=(-DSP_PROFILE) ;;
        2) flags+=(-DSP_PROFILE -DSP_SCRATCH_CONTROL) ;;
        *) echo "SP_PROFILE must be 0, 1 or 2" >&2; exit 2 ;;
    esac
    case ${SP_FP16:-0} in
        0) ;;
        1) flags+=(-DSP_FP16) ;;
        *) echo "SP_FP16 must be 0 or 1" >&2; exit 2 ;;
    esac
    case ${SP_COMPACT:-0} in
        0) ;;
        1) [[ ${SP_BUDGET:-0} == 2 ]] || { echo "Compact requires SP_BUDGET=2" >&2; exit 2; }
           flags+=(-DSP_COMPACT) ;;
        *) echo "SP_COMPACT must be 0 or 1" >&2; exit 2 ;;
    esac
    if [[ ${SP_COMPACT_STABLE:-0} == 1 ]]; then
        [[ ${SP_COMPACT:-0} == 1 ]] || exit 2
        flags+=(-DSP_COMPACT_STABLE)
    fi
    case ${SP_COMPACT_DETAIL:-0} in
        0) ;;
        1) [[ ${SP_COMPACT_STABLE:-0} == 1 ]] || { echo "Detail requires stable Compact" >&2; exit 2; }
           flags+=(-DSP_COMPACT_DETAIL) ;;
        *) exit 2 ;;
    esac
    case ${SP_COMPACT_GUARD:-0} in
        0) ;;
        1) [[ ${SP_COMPACT_DETAIL:-0} == 1 ]] || { echo "Guard requires adaptive detail" >&2; exit 2; }
           flags+=(-DSP_COMPACT_GUARD) ;;
        *) exit 2 ;;
    esac
    if [[ ${SP_COMPACT_PAIR:-0} == 1 ]]; then
        [[ ${SP_COMPACT_GUARD:-0} == 1 && ${SP_COMPACT_REPEAT:-0} == 0 ]] || exit 2
        flags+=(-DSP_COMPACT_PAIR)
    fi
    if [[ ${SP_COMPACT_REPEAT:-0} == 1 ]]; then
        [[ ${SP_COMPACT_GUARD:-0} == 1 ]] || exit 2
        flags+=(-DSP_COMPACT_REPEAT)
    fi
    if [[ ${SP_HANGAR_VISUAL:-0} == 1 ]]; then
        [[ $profile == hangar && ${SP_BUDGET:-0} == 2 ]] || exit 2
        flags+=(-DSP_HANGAR_VISUAL)
    fi
    bash "$game/../$profile/shaders.sh" "$out"
    if [[ ${SP_FP16:-0} == 1 ]]; then
        python3 "$src/fp16_inventory.py" "$4" "$out/inventory.h" --modules "$out/precision"
        for module in "$out"/precision/*.spv; do
            spirv-val --target-env vulkan1.2 "$module"
        done
        echo "987bc8ad5542bb1c3bffeeb19493668d0d1be9910177ae63823f655bd3ab702b  $out/inventory.h" | sha256sum -c -
    else
        cp "$4" "$out/inventory.h"
        echo "af72ead07497de1b3bfab7b62bf0f2d6c0210a0caa0e546406269ea5f882c7d2  $out/inventory.h" | sha256sum -c -
    fi
    if [[ ${SP_COMPACT:-0} == 1 ]]; then
        mv "$out/inventory.h" "$out/half.h"
        python3 "$src/compact_inventory.py" "$out/half.h" "$out/inventory.h" --modules "$out/precision"
        for module in "$out"/precision/*.spv; do
            spirv-val --target-env vulkan1.2 "$module"
        done
        echo "a38f05e74f84d62cc6ce2bfc1575009827016ed880d00753445ebc7b723fa05f  $out/inventory.h" | sha256sum -c -
    fi
    shader=Kits/FidelityFX/framegeneration/fsr3/internal/shaders/ffx_opticalflow_compute_luminance_pyramid_pass.hlsl
    (cd "$5" && grep -F "  $shader" "$src/../../cmake/fsr31.sha256" | sha256sum -c -)
    head -n 21 "$5/$shader" > "$out/FidelityFX.txt"
    if [[ ${SP_EMBEDDED:-0} == 1 ]]; then flags+=(-DSP_EMBEDDED); fi
    for unit in app camera scene render effects compare capture pace motion; do
        target_cc -std=c99 -fno-math-errno -Wall -Wextra -Werror -Wno-unreachable-code-generic-assoc \
            -DSP_PS5 "${flags[@]}" -DOF_ENABLE_RADV -I"$driver/include" -I"$out" -I"$src/../../include" \
            -I"$src/../../src/radv" -c "$game/$unit.c" -o "$out/$unit.o"
        objects+=("$out/$unit.o")
    done
    if [[ ${SP_EMBEDDED:-0} == 1 ]]; then
        [[ ${SP_COMPACT_PAIR:-0} == 1 && ${SP_PROFILE:-0} == 1 ]] || exit 2
        (cd "$src/../.." && PS5_VULKAN="$root" bash tools/build_compact.sh --embedded "$4" "$out/sdk")
        for unit in pass present; do
            target_cc -std=c99 -Wall -Wextra -Werror "${flags[@]}" -I"$driver/include" -I"$out" \
                -c "$src/../../src/radv/$unit.c" -o "$out/$unit.o"
            objects+=("$out/$unit.o")
        done
        sha256sum "$out/sdk/lib/libopenframe-fg.a"
        objects+=("$out/sdk/lib/libopenframe-fg.a")
    elif [[ ${SP_COMPACT_PAIR:-0} == 1 ]]; then
        sdk_objects=()
        for unit in pass temporal flow generation layers present compact_api; do
            target_cc -std=c99 -Wall -Wextra -Werror -Wno-unreachable-code-generic-assoc \
                -DOF_ENABLE_RADV -DSP_PROFILE -DSP_BUDGET -DSP_FP16 -DSP_COMPACT \
                -DSP_COMPACT_STABLE -DSP_COMPACT_DETAIL -DSP_COMPACT_GUARD -DSP_COMPACT_PAIR \
                -I"$driver/include" -I"$out" -I"$src/../../include" \
                -c "$src/../../src/radv/$unit.c" -o "$out/$unit.o"
            sdk_objects+=("$out/$unit.o")
        done
        llvm-ar rcsD "$out/libopenframe-compact.a" "${sdk_objects[@]}"
        sha256sum "$out/libopenframe-compact.a"
        objects+=("$out/libopenframe-compact.a")
    else
        for unit in pass temporal flow generation layers present; do
            target_cc -std=c99 -Wall -Wextra -Werror "${flags[@]}" -I"$driver/include" -I"$out" \
                -c "$src/../../src/radv/$unit.c" -o "$out/$unit.o"
            objects+=("$out/$unit.o")
        done
    fi
else
    build_probe "$@"
fi
for unit in app_crt app_cpp_runtime; do
    target_cc -std=c++20 -fno-exceptions -fno-rtti -c "$native/$unit.cpp" -o "$out/$unit.o"
    objects+=("$out/$unit.o")
done

# Build import declarations only. System implementations stay on the console.
stub_dir="$root/vendor/ps5/sdk/stubs"
for lib in libSceAgc libSceAgcDriver; do
    stub=agc_canary_link_stub
    if [[ $lib == libSceAgcDriver ]]; then stub=agc_driver_canary_link_stub; fi
    target_cc -std=c11 -fPIC -c "$stub_dir/$stub.c" -o "$out/$lib.o"
    "$sdk/bin/prospero-lld" --shared -soname "$lib.prx" "$out/$lib.o" -o "$out/$lib.so"
done

if [[ $standalone == 1 ]]; then
    "$sdk/bin/prospero-lld" -T "$root/tooling/psbc/ps5-pie-unwind.ld" -L "$native" \
        --eh-frame-hdr --gc-sections --version-script "$native/app-symbols.map" \
        --exclude-libs=ALL -e _start -o "$out/openframe.pie" "${objects[@]}" \
        "$sdk/target/lib/libps5platform.a" --as-needed "$out/libSceAgc.so" \
        "$out/libSceAgcDriver.so" "$sdk"/target/lib/*.so
else
source "$root/tools/radv-link.sh"
radv_link_recipe "$root" "$sdk" "$archive"
echo '{ local: __wrap_mkstemp; __wrap_readlink; };' > "$out/local.map"
link_pie() {
    "$sdk/bin/prospero-lld" "${radv_linker_script[@]}" --eh-frame-hdr "${radv_link_flags[@]}" \
        --wrap=mkstemp --wrap=readlink --version-script "$out/local.map" "$@" \
        --version-script "$native/app-symbols.map" --exclude-libs=ALL -e _start \
        -o "$out/openframe.pie" "${objects[@]}" "$out/libSceAgc.so" "$out/libSceAgcDriver.so" \
        "${radv_link_inputs[@]}" --as-needed "$sdk"/target/lib/*.so
}
link_pie
# LLD 18 leaves unimplemented Mesa dispatch slots as dynamic weak imports.
# Resolve only those still weak and undefined after the whole-archive link.
llvm-nm -u "$out/openframe.pie" | awk '
    $1 == "w" && $2 ~ /^(annotate|ctx|radv|rmv|rra|sqtt|threaded|utrace|vk|wsi)_[A-Za-z0-9_]+$/ {
        print "--defsym=" $2 "=0"
    }' > "$out/optional.rsp"
if [[ -s "$out/optional.rsp" ]]; then
    link_pie "@$out/optional.rsp"
fi
fi

# Build the upstream host linker from the pinned sources and host zlib.
zlib="$root/.deps/native/zlib/root/usr"
"${CXX:-clang++}" -std=c++20 -O2 -I"$zlib/include" \
    "$native"/{native_app_builder,self_container,elf_object,sce_module_writer}.cpp \
    "$zlib/lib/libz.a" -o "$out/elf-tool"
"$out/elf-tool" link --in "$out/openframe.pie" --out "$out/eboot.elf" \
    --stub-dir "$sdk/target/lib" --stub "$out/libSceAgc.so" --stub "$out/libSceAgcDriver.so" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf

python3 "$src/verify_link.py" "$out/openframe.pie" "$out/eboot.elf" "$profile" > "$out/imports.txt"
head -n 6 "$out/imports.txt"
if [[ $standalone == 0 ]]; then cp "$archive" "$out/"; fi
{
    echo "PS5_Vulkan: $vk_revision"
    if [[ ${OF_AGC14:-0} == 1 ]]; then
        echo "Native AGC interpolation: FGNG 818e3108fc49ed38324f4fdb3623a7db08ff30a0 GPL-3.0-or-later, private only"
        if [[ ${OF_AGC_V3:-0} == 1 ]]; then
            echo "AGC v3: GPU timestamps tiled=${OF_AGC_TILED:-0} barriers=${OF_AGC_BARRIERS:-0}"
        elif [[ ${OF_AGC_V2:-0} == 1 ]]; then echo "AGC v2: phase timings and scoped writeback"; fi
    fi
    if [[ ${OF_NATIVE_LAB:-56} == 64 ]]; then
        if [[ -n ${OF_SCENE68:-} ]]; then echo "Present Lab ${OF_ASYNC69:+async69 }scene68 $profile RADV FP16 + AGC Flow33 private local use only"
        else echo "Present Lab: v64 standalone AGC UHD PQ Flow33 compact65=${OF_COMPACT65:-0} private local use only"
        fi
    elif [[ ${OF_NATIVE_LAB:-56} == 76 ]]; then
        if [[ ${OF_SOURCE79:-0} == 1 ]]; then
            echo "Present Lab 79 $profile RADV SDR AGC SDK Flow33 private local use only"
        else
            echo "Present Lab 76 $profile RADV SDR AGC SDK Flow33/50 private local use only"
        fi
    elif [[ ${OF_NATIVE_LAB:-56} == 73 ]]; then
        echo "Present Lab: v73 AGC SDK 1080p SDR Flow 33 GPL-3.0-or-later private local use only"
    elif [[ ${OF_NATIVE_LAB:-56} == 60 ]]; then
        echo "Present Lab: v60 synthetic standalone AGC"
    elif [[ $profile == present ]]; then
        echo "Present Lab: v3 GPU sources and paced SDR compute"
    elif [[ $profile == lab-* ]]; then
        if [[ -n ${OF_AUTO51:-} ]]; then
            echo "Present Lab: Flow 33 automatic ${OF_AUTO51_TEST:-normal} continuous52_53=${OF_CONT52:-0} recovery54=${OF_RECOVER54:-0} native56=${OF_NATIVE56:-0}"
            if [[ ${OF_NATIVE56:-0} == 1 ]]; then echo "Native lab: ${OF_NATIVE_LAB:-56}"; fi
        elif [[ ${OF_LOAD49:-0} == 1 ]]; then
            echo "Present Lab: v49 Hangar Vulkan GPU load with scheduled linear AGC V3 $profile graph50=${OF_GRAPH50:-0}"
        elif [[ ${OF_GRAPH50:-0} == 1 ]]; then
            echo "Present Lab: v50 experimental graph heights 2160 1440 1080 Flow33 quality=${OF_SURFACE15:-0}"
        elif [[ ${OF_SURFACE63:-0} == 1 ]]; then
            echo "Present Lab: v63 Vulkan Flow33 PQ 3840x2160 private local use only $profile"
        elif [[ ${OF_SURFACE46:-0} == 1 ]]; then
            echo "Present Lab: v46 VideoOut PQ $profile"
        elif [[ ${OF_SURFACE41:-0} == 1 ]]; then
            echo "Present Lab: v41 NGP1 live OGM X2 private local use only $profile"
        elif [[ ${OF_SURFACE40:-0} == 1 ]]; then
            echo "Present Lab: v40 NGP1 OGM X2 private local use only $profile"
        elif [[ ${OF_SURFACE33:-0} == 1 ]]; then
            echo "Present Lab: v33 NGP1 visual X2 private local use only $profile"
        elif [[ ${OF_SURFACE32:-0} == 1 ]]; then
            echo "Present Lab: v32 NGP1 SDR replay X2 private local use only $profile"
        elif [[ ${OF_SURFACE31:-0} == 1 ]]; then
            echo "Present Lab: v31 NGP1 UHD fixture X2 private local use only $profile"
        elif [[ ${OF_SURFACE30:-0} == 1 ]]; then
            echo "Present Lab: v30 NGP1 variable X2 private local use only $profile"
        elif [[ ${OF_SURFACE29:-0} == 1 ]]; then
            echo "Present Lab: v29 NGP1 X2 latency private local use only $profile"
        elif [[ ${OF_SURFACE28:-0} == 1 ]]; then
            echo "Present Lab: v28 NGP1 X2 occlusion private local use only $profile"
        elif [[ ${OF_SURFACE27:-0} == 1 ]]; then
            echo "Present Lab: v27 NGP1 fractional quality private local use only $profile"
        elif [[ ${OF_SURFACE26:-0} == 1 ]]; then
            echo "Present Lab: v26 NGP1 X2/X3/X4 private local use only $profile"
        elif [[ ${OF_SURFACE25:-0} == 1 ]]; then
            echo "Present Lab: v25 NGP1 adaptive display private local use only $profile"
        elif [[ ${OF_SURFACE23:-0} == 1 ]]; then
            echo "Present Lab: v23 NGP1 flow 33 capture private local use only $profile"
        elif [[ ${OF_SURFACE20:-0} == 1 ]]; then
            echo "Present Lab: v20 NGP1 flow 33 generation private local use only $profile"
        elif [[ ${OF_SURFACE19:-0} == 1 ]]; then
            echo "Present Lab: v19 NGP1 flow 33 interpolation private local use only $profile"
        elif [[ ${OF_SURFACE18:-0} == 1 ]]; then
            echo "Present Lab: v18 NGP1 flow 33 pacing private local use only $profile"
        elif [[ ${OF_SURFACE17:-0} == 1 ]]; then
            echo "Present Lab: v17 NGP1 flow 33 portable private local use only $profile"
        elif [[ ${OF_SURFACE16:-0} == 1 ]]; then
            echo "Present Lab: v16 NGP1 flow 33 integrated private local use only $profile"
        elif [[ ${OF_SURFACE15:-0} == 1 ]]; then
            echo "Present Lab: v15 NGP1 flow quality private local use only $profile"
        elif [[ ${OF_SURFACE14:-0} == 1 ]]; then
            echo "Present Lab: v14 NGP1 flow 50/33/25 private local use only $profile"
        elif [[ -n ${OF_NGP_KIT:-} ]]; then
            echo "Present Lab: v5 NGP1 flow 50 private local use only $profile"
        else
            echo "Present Lab: v4 final color $profile"
        fi
    elif [[ $profile != probe ]]; then
        echo "Viewer: $profile SP_PROFILE=${SP_PROFILE:-0} SP_FP16=${SP_FP16:-0} SP_BUDGET=${SP_BUDGET:-0} SP_COMPACT=${SP_COMPACT:-0} SP_HANGAR_VISUAL=${SP_HANGAR_VISUAL:-0} SP_COMPACT_STABLE=${SP_COMPACT_STABLE:-0} SP_COMPACT_DETAIL=${SP_COMPACT_DETAIL:-0} SP_COMPACT_GUARD=${SP_COMPACT_GUARD:-0} SP_COMPACT_REPEAT=${SP_COMPACT_REPEAT:-0} SP_COMPACT_PAIR=${SP_COMPACT_PAIR:-0} SP_EMBEDDED=${SP_EMBEDDED:-0}"
    fi
    if [[ $standalone == 1 ]]; then
        echo "Standalone AGC: synthetic probe, no RADV archive linked"
    else
        grep -v '^fork:' "$driver/PROVENANCE.txt"
    fi
    clang --version | head -n 1
    "$sdk/bin/prospero-lld" --version
} > "$out/PROVENANCE.txt"
cd "$out"
extra=(inventory.h FidelityFX.txt)
archives=(libvulkan_radeon.ps5.a)
if [[ ${OF_NATIVE_LAB:-56} == 64 ]]; then
    archives=()
    extra=(agc_private.h convert55.h {scene63,in2160,out2160,real,summary}.{spv,ngs})
    if [[ ${OF_COMPACT65:-0} == 1 ]]; then extra+=(flow65.ngp packed65.{spv,ngs}); fi
    if [[ ${OF_RUNTIME67:-0} == 1 ]]; then extra+=(libopenframe-agc66.a runtime66.h); fi
    if [[ -n ${OF_SCENE68:-} ]]; then archives=(libvulkan_radeon.ps5.a); extra+=(sp_vert.h sp_frag.h runtime.imports); fi
elif [[ ${OF_NATIVE_LAB:-56} == 76 ]]; then
    archives+=(sdk/lib/libopenframe_agc.a)
    extra=(sdk/include/openframe/agc.h sp_vert.h sp_frag.h convert55.h swap76.spv swap76.ngs)
elif [[ ${OF_NATIVE_LAB:-56} == 73 ]]; then
    archives=(sdk/lib/libopenframe_agc.a)
    extra=(sdk/include/openframe/agc.h)
elif [[ ${OF_NATIVE_LAB:-56} == 60 ]]; then
    archives=()
    extra=(agc_private.h convert55.h {in1080,in1440,in2160,out1080,out1440,out2160,real}.{spv,ngs}
           graph{1080,1440,2160}.ngp)
elif [[ $profile == present ]]; then
    extra=(lab_{blend,orbit,coast}.{h,spv})
elif [[ $profile == lab-* ]]; then
    extra=(lab_blend.h lab_blend.spv sp_vert.h sp_frag.h)
    if [[ -n ${OF_NGP_KIT:-} ]]; then extra+=(ngp_private.h lab_ngp_{input,output,tiled}.{h,spv} lab_summary.{h,spv}); fi
    if [[ ${OF_SURFACE63:-0} == 1 ]]; then extra+=(lab_scene63.{h,spv}); fi
    if [[ ${OF_LOAD49:-0} == 1 ]]; then extra+=(lab_load49.{h,spv}); fi
    if [[ ${OF_NATIVE56:-0} == 1 ]]; then
        extra+=(convert55.h {in1080,in1440,in2160,out1080,out1440,out2160,real}.{spv,ngs} presenter56.imports)
        if [[ ${OF_NATIVE_LAB:-56} == init59 ]]; then extra+=(init59.imports); fi
    fi
    if [[ ${OF_GRAPH50:-0} == 1 ]]; then
        extra+=(lab_ngp_{input,tiled}{1080,1440}.{h,spv})
        if [[ -n ${OF_AUTO51:-} ]]; then extra+=(graph{1080,1440,2160}.ngp)
        else extra+=(graph{1080,1440}.{txt,ngp}); fi
    fi
elif [[ $profile == probe ]]; then
    extra=(inventory.h frozen.h install/lib/* install/include/openframe/* install/share/OpenFrame/*)
fi
sha256sum "${archives[@]}" openframe.pie eboot.elf imports.txt PROVENANCE.txt "${extra[@]}" > SHA256SUMS
sha256sum -c SHA256SUMS
