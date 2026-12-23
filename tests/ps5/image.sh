#!/usr/bin/env bash
# Build a file-backed volume without mounting or opening a device.
set -euo pipefail
title=PPSA99317
name=OpenFrame-RADV-PPSA99317.exfat
size=64M
if [[ $# == 2 && $2 == --present ]]; then
    title=PPSA99320
    name=OpenFrame-Present-PPSA99320.exfat
elif [[ $# == 2 && $2 == --lab-hangar ]]; then
    title=PPSA99321
    name=OpenFrame-Lab-Hangar-PPSA99321.exfat
    size=224M
elif [[ $# == 2 && $2 == --lab-sponza ]]; then
    title=PPSA99322
    name=OpenFrame-Lab-Sponza-PPSA99322.exfat
    if [[ ${OF_LAB17_HANGAR_SLOT:-0} == 1 ]]; then
        [[ ${OF_SURFACE17:-0} == 1 || ${OF_SCENE68:-0} == 1 ]] || exit 2
        title=PPSA99321
        name=OpenFrame-Lab-Hangar-PPSA99321.exfat
    fi
    size=384M
    if [[ ${OF_SURFACE32:-0} == 1 ]]; then size=1344M; fi
elif [[ $# == 2 && $2 == --sponza ]]; then
    title=PPSA99318
    name=OpenFrame-Sponza-PPSA99318.exfat
    size=384M
elif [[ $# == 2 && $2 == --hangar ]]; then
    title=PPSA99319
    name=OpenFrame-Hangar-PPSA99319.exfat
    size=224M
elif [[ $# != 1 ]]; then
    echo "usage: bash tests/ps5/image.sh STAGE_DIR" >&2
    exit 2
fi
if [[ ${OF_NATIVE_LAB:-0} == 76 && ${2:-} == --lab-* ]]; then
    title=PPSA99320
    name=OpenFrame-Present-PPSA99320.exfat
fi
cd "$1"
[[ ! -e "$name" && ! -L "$name" ]] || { echo "Image already exists" >&2; exit 1; }
sha256sum --check --strict SHA256SUMS
work=$(mktemp -d .image.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
image="$work/$name"
truncate -s "$size" "$image"
mkfs.exfat -c 64K -L OPENFRAME "$image"
mkdir -p "$work/check/homebrew/$title"
python3 - "$image" "$work/check" "$title" <<'PY'
from pathlib import Path
import sys
from FATtools import Volume

image, check, title_id = sys.argv[1:]
title = Path("homebrew") / title_id
volume = Volume.vopen(image, "r+b")
Volume.copy_tree_in(str(title), volume)
Volume.vclose(volume)
with open(image, "rb") as stream:
    boot = stream.read(512)
if boot[3:11] != b"EXFAT   " or boot[108:110] != bytes([9, 7]):
    raise SystemExit("Unexpected filesystem or sector/cluster layout")
volume = Volume.vopen(image, "rb")
Volume.copy_tree_out(volume, str(Path(check) / title))
Volume.vclose(volume)
PY
fsck.exfat -n "$image"
diff -qr "homebrew/$title" "$work/check/homebrew/$title"
(cd "$work/check" && sha256sum --check --strict ../../SHA256SUMS)
mv -nT "$image" "$name"
test ! -e "$image"
sha256sum "$name"
