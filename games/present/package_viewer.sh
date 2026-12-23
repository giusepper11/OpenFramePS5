#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 5 || ( $1 != hangar && $1 != sponza ) ]]; then
    echo "usage: bash games/present/package_viewer.sh hangar|sponza PS5_Vulkan SCENE_BIN CREDIT_DIR NEW_OUTPUT_DIR" >&2
    exit 2
fi
tools=$(realpath "$(dirname "$0")/../../tests/ps5")
if [[ ${OF_SURFACE41:-0} == 1 ]]; then
    [[ ${OF_SURFACE40:-0} == 0 && ${OF_SURFACE30:-0} == 0 ]] || exit 2
    export OF_SURFACE29=1
fi
if [[ ${OF_SURFACE40:-0} == 1 ]]; then export OF_SURFACE33=1; fi
if [[ ${OF_SURFACE33:-0} == 1 ]]; then export OF_SURFACE32=1; fi
if [[ ${OF_SURFACE32:-0} == 1 ]]; then
    : "${OF_REPLAY_DIR:?set the private replay directory}"
    for clip in clip0 clip1; do
        [[ $(stat -c %s "$OF_REPLAY_DIR/$clip.bgra") == 505958400 ]] || exit 2
    done
    export OF_SURFACE31=1
fi
if [[ ${OF_SURFACE31:-0} == 1 ]]; then
    [[ $1 == sponza && -n ${OF_NGP_KIT:-} && ${OF_SURFACE30:-0} == 0 ]] || exit 2
    export OF_SURFACE30=1
fi
if [[ ${OF_SURFACE30:-0} == 1 ]]; then
    [[ ${OF_SURFACE29:-0} == 0 ]] || exit 2
    export OF_SURFACE29=1
fi
if [[ ${OF_SURFACE29:-0} == 1 ]]; then
    [[ $1 == sponza && ${OF_SURFACE20:-0} == 0 ]] || exit 2
    export OF_SURFACE20=1
fi
if [[ ${OF_SURFACE28:-0} == 1 ]]; then
    [[ ${OF_SURFACE27:-0} == 0 ]] || exit 2
    export OF_SURFACE27=1
fi
if [[ ${OF_SURFACE27:-0} == 1 ]]; then
    [[ ${OF_SURFACE26:-0} == 0 ]] || exit 2
    export OF_SURFACE26=1
fi
if [[ ${OF_SURFACE26:-0} == 1 ]]; then
    [[ $1 == sponza ]] || exit 2
    export OF_SURFACE17=1
fi
if [[ ${OF_SURFACE25:-0} == 1 ]]; then
    [[ $1 == sponza && ${OF_SURFACE23:-0} == 0 && ${OF_SURFACE20:-0} == 0 ]] || exit 2
    export OF_SURFACE20=1
fi
if [[ ${OF_SURFACE23:-0} == 1 ]]; then
    [[ $1 == sponza && ${OF_SURFACE20:-0} == 0 ]] || exit 2
    export OF_SURFACE20=1
fi
if [[ ${OF_SURFACE20:-0} == 1 ]]; then
    [[ ${OF_SURFACE19:-0} == 0 ]] || exit 2
    export OF_SURFACE19=1
fi
if [[ ${OF_SURFACE19:-0} == 1 ]]; then
    [[ ${OF_SURFACE18:-0} == 0 ]] || exit 2
    export OF_SURFACE18=1
fi
if [[ ${OF_SURFACE18:-0} == 1 ]]; then
    [[ ${OF_SURFACE17:-0} == 0 ]] || exit 2
    export OF_SURFACE17=1
fi
credit=credits_license.txt
if [[ $1 == hangar ]]; then credit=LICENSE.md; fi
[[ -s $3 && -s $4/$credit ]] || { echo "Missing scene or credits" >&2; exit 2; }
if [[ ${OF_SCENE68:-0} == 1 || ${OF_NATIVE_LAB:-0} == 76 ]]; then
    python3 - "$1" "$3" <<'PY'
import struct, sys
with open(sys.argv[2], "rb") as scene:
    magic, version, _, _, layers, side, cameras, levels = struct.unpack("<8I", scene.read(32))
expected = (512, 10) if sys.argv[1] == "hangar" else (1024, 11)
if (magic, version, cameras) != (0x3153504F, 2, 6) or (side, levels) != expected:
    raise SystemExit("Lab 68 requires the matching OPS1 v2 scene")
PY
fi
mkdir -p "$(dirname "$5")"
mkdir -- "$5"
bash "$tools/link.sh" "$2" "--lab-$1" "$5/link"
bash "$tools/stage.sh" "$2" "$5/link" "$4" "$5/stage" "--lab-$1" "$3"
bash "$tools/image.sh" "$5/stage" "--lab-$1"
