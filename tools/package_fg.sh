#!/usr/bin/env bash
# Build a standalone PS5 archive. Run from the repository root.
set -euo pipefail
if [[ $# != 3 || $3 != *.zip || -e $3 ]]; then
    echo "usage: PS5_VULKAN=... bash tools/package_fg.sh inventory.h AMD_TREE NEW_PACKAGE.zip" >&2
    exit 2
fi
: "${PS5_VULKAN:?Set PS5_VULKAN to the prepared checkout}"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
sdk="$work/OpenFrame-FG"
shader=Kits/FidelityFX/framegeneration/fsr3/internal/shaders/ffx_opticalflow_compute_luminance_pyramid_pass.hlsl
manifest=$(realpath cmake/fsr31.sha256)
(cd "$2" && grep -F "  $shader" "$manifest" | sha256sum -c -)
bash tools/build_compact.sh --embedded "$1" "$sdk"
mkdir "$sdk/examples"
install -m 644 examples/fg_vulkan.c tests/ps5/test_fg_embedded.c "$sdk/examples/"
install -m 644 LICENSE docs/fg-vulkan.md docs/fg-compatibility.md "$sdk/"
head -n 21 "$2/$shader" > "$sdk/FidelityFX.txt"
bash tests/ps5/check_fg_archive.sh "$sdk"
python3 - "$sdk" "$3" <<'PY'
from pathlib import Path
import sys
import zipfile

prefix = Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "x", compression=zipfile.ZIP_DEFLATED) as package:
    for path in sorted(prefix.rglob("*")):
        if path.is_file():
            package.write(path, path.relative_to(prefix.parent))
with zipfile.ZipFile(sys.argv[2]) as package:
    if package.testzip():
        raise SystemExit("Corrupt package")
PY
sha256sum "$3"
