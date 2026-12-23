#!/usr/bin/env bash
set -euo pipefail

out=${1:?usage: convert55.sh OUTPUT_DIRECTORY}
dir=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out"

glslang=("${GLSLANG_VALIDATOR:-glslangValidator}")
optimizer=("${SPIRV_OPT:-spirv-opt}")
if [ -n "${FGNG_SHADER_KIT:-}" ]; then
    kit=$(cd "$FGNG_SHADER_KIT" && pwd)
    loader=(env -u LD_LIBRARY_PATH -u LD_PRELOAD "$kit/lib/ld-linux-x86-64.so.2"
        --inhibit-cache --library-path "$kit/lib")
    glslang=("${loader[@]}" "$kit/bin/glslang")
    optimizer=("${loader[@]}" "$kit/bin/spirv-opt")
    compiler=("${loader[@]}" "$kit/bin/ngsc")
else
    compiler=("${NGSC:?set NGSC or FGNG_SHADER_KIT}")
fi

compile() {
    local name=$1 source_file=convert55.comp
    if [[ ${OF_NATIVE_LAB:-56} == 64 ]]; then
        case $name in
            scene63|summary) source_file="../$name.comp" ;;
            *) source_file=convert64.comp ;;
        esac
    fi
    shift
    local source_path="$dir/$source_file"
    if [[ $name == swap76 ]]; then source_path="$dir/swap76.comp"; fi
    if [[ $name == packed65 ]]; then source_path="$out/packed65.comp"; fi
    "${glslang[@]}" -V --target-env vulkan1.1 -I"$dir/.." "$@" \
        -o "$out/$name.raw.spv" "$source_path"
    "${optimizer[@]}" -Os --strip-debug --target-env=vulkan1.1 \
        "$out/$name.raw.spv" -o "$out/$name.spv"
    rm "$out/$name.raw.spv"
    "${SPIRV_VAL:-spirv-val}" --target-env vulkan1.1 "$out/$name.spv"
    "${compiler[@]}" "$out/$name.spv" "$out/$name.ngs"
}

if [[ ${OF_NATIVE_LAB:-56} == 64 ]]; then
    if [[ ${OF_COMPACT65:-0} == 1 ]]; then
        build_profile() {
            local out=$1
            mkdir -p "$out"
            python3 -B "$dir/pack65.py" prepare "$kit" "$out" ${2:+"$2"}
            compile packed65
            python3 -B "$dir/pack65.py" assemble "$kit" "$out"
        }
        if [[ ${OF_SDK72:-0} == 1 ]]; then
            for height in 1080 1440 2160; do
                build_profile "$out/profile$height" "$height"
            done
            cp "$out/profile2160"/{packed65.spv,packed65.ngs,flow65.ngp} "$out/"
        else
            build_profile "$out"
        fi
        compile scene63 -DLAB_COMPACT65
        compile summary -DLAB_HDR63 -DLAB_COMPACT65 ${OF_SCENE68:+-DLAB_SCENE68} ${OF_TILED71:+-DLAB_TILED71}
    else
        compile scene63
        compile summary -DLAB_HDR63
    fi
    compile in2160 -DLAB_HDR63 -DINPUT64
    compile out2160 -DLAB_HDR63 ${OF_TILED71:+-DLAB_TILED71}
    compile real -DLAB_HDR63 -DREAL64
elif [[ ${OF_NATIVE_LAB:-56} == 76 ]]; then
    compile swap76
else
for height in 1080 1440 2160; do
    width=$((height * 16 / 9))
    compile "in$height" -DLAB55_INPUT=1 -DGRAPH_W="$width" -DGRAPH_H="$height"
    compile "out$height" -DGRAPH_W="$width" -DGRAPH_H="$height"
done
compile real -DLAB55_REAL=1
fi

python3 - "$out" <<'PY'
from pathlib import Path
from struct import unpack_from
import sys
import os

out = Path(sys.argv[1])
names = ("in1080", "in1440", "in2160", "out1080", "out1440", "out2160", "real")
if os.environ.get("OF_NATIVE_LAB") == "76":
    names = ("swap76",)
if os.environ.get("OF_NATIVE_LAB") == "64":
    names = ("scene63", "in2160", "out2160", "real", "summary")
lines = ["#ifndef OPENFRAME_CONVERT55_H", "#define OPENFRAME_CONVERT55_H", ""]
for name in names:
    data = (out / f"{name}.ngs").read_bytes()
    words = unpack_from("<16I", data)
    count = 4 if name == "summary" else 2
    group = (1, 1, 1) if name == "summary" else (8, 8, 1)
    bindings = [unpack_from("<BBHI", data, 64 + i * 8) for i in range(count)]
    sampled = {"summary": 2, "out2160": 1}.get(name, 0) if os.environ.get("OF_TILED71") else 0
    expected = [(i, 2, 48, i*48) if i < sampled else (i, 3, 16, i*16+32*sampled) for i in range(count)]
    if (words[0] != 0x3153474E or words[1] < 80 or words[1] % 16
            or not words[2] or words[2] % 4 or words[1] + words[2] != len(data)
            or words[4:7] != group or words[12:15] != (16 * count + 32 * sampled, 2, count)
            or sorted(bindings) != expected):
        raise SystemExit(f"Unexpected NGS ABI for {name}")
    lines.append(f"static const unsigned char convert55_{name}[] __attribute__((aligned(16))) = {{")
    for offset in range(0, len(data), 24):
        lines.append("    " + ", ".join(map(str, data[offset:offset + 24])) + ",")
    lines.extend(("};", ""))
lines.append("#endif")
(out / "convert55.h").write_text("\n".join(lines) + "\n", encoding="ascii")
PY
