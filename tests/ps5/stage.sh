#!/usr/bin/env bash
# Local standalone homebrew diagnostic only. Never install into the SDK.
set -euo pipefail
profile=probe
title=PPSA99317
if [[ $# == 4 && $3 == --present ]]; then
    profile=present
    title=PPSA99320
elif [[ $# == 6 && ( $5 == --sponza || $5 == --hangar || $5 == --lab-hangar || $5 == --lab-sponza ) ]]; then
    profile=${5#--}
    title=PPSA99318
    if [[ $profile == hangar ]]; then title=PPSA99319; fi
    if [[ $profile == lab-hangar ]]; then title=PPSA99321; fi
    if [[ $profile == lab-sponza ]]; then title=PPSA99322; fi
    if [[ ${OF_LAB17_HANGAR_SLOT:-0} == 1 ]]; then
        [[ $profile == lab-sponza && ( ${OF_SURFACE17:-0} == 1 || ${OF_SCENE68:-0} == 1 ) ]] || exit 2
        title=PPSA99321
    fi
    if [[ ${OF_NATIVE_LAB:-0} == 76 && $profile == lab-* ]]; then title=PPSA99320; fi
    scene=$(realpath "$6")
elif [[ $# != 4 ]]; then
    echo "usage: bash tests/ps5/stage.sh PS5_Vulkan LINK_DIR AMD_TREE NEW_OUTPUT_DIR" >&2
    exit 2
fi
src=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$1")
link=$(realpath "$2")
if [[ $profile != present ]]; then amd=$(realpath "$3"); fi
out=$(realpath -m "$4")
pin=7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc
if [[ -e "$out" || -L "$out" ]]; then
    echo "Use a new output directory" >&2
    exit 2
fi
[[ $(git -C "$root" rev-parse HEAD) == "$pin" ]]
git -C "$root" diff --quiet HEAD -- tools tooling runtime sce_sys LICENSE NOTICE.md
grep -Fxq "PS5_Vulkan: $pin" "$link/PROVENANCE.txt"
(cd "$link" && sha256sum --check --strict SHA256SUMS)
python3 "$src/verify_link.py" "$link/openframe.pie" "$link/eboot.elf" "$profile" | cmp - "$link/imports.txt"

# Upstream generates and checks two copies from its clean-room manifests.
bash "$root/tools/rebuild-libc.sh"
tool="$root/build/runtime-shim/ps5-native-tool"
mkdir -p "$(dirname "$out")"
work=$(mktemp -d "$(dirname "$out")/.openframe.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
app="$work/homebrew/$title"
mkdir -p "$app/sce_sys" "$app/sce_module" "$app/licenses"
python3 "$src/icon.py" "$app/sce_sys/icon0.png" "${profile#lab-}"
cp "$src/../../LICENSE" "$app/licenses/OpenFrame.txt"
cp "$root/LICENSE" "$app/licenses/PS5_Vulkan.txt"
cp "$root/NOTICE.md" "$app/licenses/PS5_Vulkan.md"
assets=()
if [[ $profile == present ]]; then
    {
        echo "OpenFrame Present Lab - local diagnostic only."
        echo "See licenses/ for OpenFrame and PS5_Vulkan notices."
        echo "Runtime companion: BlackBearReloaded, GPL-3.0-or-later"
        cat "$link/PROVENANCE.txt"
    } > "$app/LEGAL.txt"
elif [[ $profile != probe ]]; then
    cp "$scene" "$app/scene.bin"
    cmp "$scene" "$app/scene.bin"
    assets=("homebrew/$title/scene.bin")
    if [[ $profile == lab-sponza && ${OF_SURFACE32:-0} == 1 ]]; then
        for clip in clip0 clip1; do
            cp "$OF_REPLAY_DIR/$clip.bgra" "$app/$clip.bgra"
            cmp "$OF_REPLAY_DIR/$clip.bgra" "$app/$clip.bgra"
            assets+=("homebrew/$title/$clip.bgra")
        done
    fi
    if [[ ${profile#lab-} == hangar ]]; then
        credit=Hangar
        cp "$amd/LICENSE.md" "$app/licenses/Hangar.md"
    else
        credit=Sponza
        cp "$amd/credits_license.txt" "$app/licenses/Sponza.txt"
    fi
    if [[ $profile != lab-* ]]; then cp "$link/FidelityFX.txt" "$app/licenses/FidelityFX.txt"; fi
    {
        echo "OpenFrame $credit - local personal use only. Do not redistribute."
        if [[ $profile == lab-* ]]; then
            echo "Present Lab. See licenses/ for OpenFrame, $credit and PS5_Vulkan notices."
        else
            echo "See licenses/ for OpenFrame, $credit, FidelityFX and PS5_Vulkan notices."
            echo "FidelityFX SDK: 7539ae8b6568ad29ed78a753404351daf3b5cca7"
        fi
        echo "Runtime companion: BlackBearReloaded, GPL-3.0-or-later"
        cat "$link/PROVENANCE.txt"
    } > "$app/LEGAL.txt"
else
    shader=Kits/FidelityFX/framegeneration/fsr3/internal/shaders/ffx_opticalflow_compute_luminance_pyramid_pass.hlsl
    (cd "$amd" && grep -F "  $shader" "$src/../../cmake/fsr31.sha256" | sha256sum -c -)
    head -n 21 "$amd/$shader" > "$app/licenses/FidelityFX.txt"
    {
        echo "OpenFrame RADV Probe - local diagnostic only. Redistribution has not been reviewed."
        echo "See licenses/ for OpenFrame, AMD shader and PS5_Vulkan notices."
        echo "FidelityFX SDK: 7539ae8b6568ad29ed78a753404351daf3b5cca7"
        echo "Runtime companion: BlackBearReloaded, GPL-3.0-or-later"
        cat "$link/PROVENANCE.txt"
    } > "$app/LEGAL.txt"
fi
cp "$root/runtime/libc.prx" "$app/sce_module/"
(cd "$app/sce_module" && sha256sum -c "$root/runtime/libc.prx.sha256")
python3 - "$root/sce_sys/param-radv.json" "$app/sce_sys/param.json" "$title" <<'PY'
import json
import os
import sys
from pathlib import Path

source, output, title = sys.argv[1:]
data = json.loads(Path(source).read_text(encoding="utf-8"))
if data["titleId"] != "PPSA99014" or data["applicationDrmType"] != "free":
    raise SystemExit("Unexpected diagnostic template")
content, name = ("OPENFRAMESPONZA1", "OpenFrame Sponza") if title == "PPSA99318" else (
    "OPENFRAMERADVPRO", "OpenFrame RADV Probe")
if title == "PPSA99319":
    content, name = "OPENFRAMEHANGAR1", "OpenFrame Hangar RT"
if title == "PPSA99320":
    content, name = "OPENFRAMEPRESENT", "OpenFrame Present Lab"
    if os.environ.get("OF_PROFILE78") == "1":
        data["attribute"] |= 0x20000000
if title == "PPSA99321":
    content, name = "OPENFRAMELABHANG", "Present Lab 4 - Hangar RT"
    if os.environ.get("OF_SURFACE63") == "1":
        name = "Present Lab 63 - Vulkan HDR"
        data["attribute"] |= 0x20000000
    if os.environ.get("OF_NATIVE_LAB") == "64":
        lab = 72 if os.environ.get("OF_SDK72") else 69 if os.environ.get("OF_ASYNC69") else 68 if os.environ.get("OF_SCENE68") else 64
        name = "Present Lab 72 - SDK" if lab == 72 else f"Present Lab {lab} - AGC HDR"
        data["attribute"] |= 0x20000000
    if os.environ.get("OF_SURFACE46") == "1":
        data["attribute"] |= 0x20000000
if title == "PPSA99322":
    content, name = "OPENFRAMELABSPON", "Present Lab 4 - Sponza"
data.update(titleId=title, conceptId=title[4:], contentId=f"UP9000-{title}_00-{content}")
data["localizedParameters"] = {"defaultLanguage": "en-US",
                               "en-US": {"titleName": name}}
data["pubtools"]["creationDate"] = "2026-12-17 00:00:00"
Path(output).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
PY

# Match the pinned RADV title builder's homebrew container format.
"$tool" self --sign --in "$link/eboot.elf" --out "$app/eboot.bin" --magic 0x1D3D154F
for file in "$app/eboot.bin" "$app/sce_module/libc.prx"; do
    "$tool" self --inspect --file "$file" | tee -a "$work/inspection.txt"
done
[[ $(grep -c '^integrity: valid$' "$work/inspection.txt") == 2 ]]
"$tool" self --extract --file "$app/eboot.bin" --out "$work/extracted.elf"
stage_profile=$profile
if [[ $profile == lab-sponza && $title == PPSA99321 ]]; then stage_profile=lab-sponza-hangar-slot; fi
python3 "$src/verify_stage.py" "$app" "$link/eboot.elf" "$work/extracted.elf" "$stage_profile"
rm "$work/extracted.elf"
(
    cd "$work"
    sha256sum "homebrew/$title"/{eboot.bin,LEGAL.txt,sce_module/libc.prx,sce_sys/*,licenses/*} "${assets[@]}" > SHA256SUMS
    sha256sum -c SHA256SUMS
)
mv -T --no-clobber "$work" "$out"
[[ ! -d "$work" ]]
echo "Staged $out/homebrew/$title"
