"""Verify local native archive membership and attribution before linking."""
from pathlib import Path
from subprocess import check_output
import sys

prefix, shader = map(Path, sys.argv[1:])
repo = Path(__file__).resolve().parents[2]
sources = {
    "include/openframe/display.h": repo / "include/openframe/display.h",
    "include/openframe/generation_vulkan.h": repo / "include/openframe/generation_vulkan.h",
    "include/openframe/generation.h": repo / "include/openframe/generation.h",
    "include/openframe/interpolation.h": repo / "include/openframe/interpolation.h",
    "include/openframe/pacing.h": repo / "include/openframe/pacing.h",
    "include/openframe/openframe.h": repo / "include/openframe/openframe.h",
    "include/openframe/fsr31.h": repo / "include/openframe/fsr31.h",
    "share/OpenFrame/LICENSE": repo / "LICENSE",
    "share/OpenFrame/adapter.md": repo / "docs/adapter.md",
}
notice = "share/OpenFrame/FidelityFX.txt"
archive = "lib/libopenframe-radv.a"
paths = {p.relative_to(prefix).as_posix() for p in prefix.rglob("*") if p.is_file()}
if paths != set(sources) | {archive, notice}:
    sys.exit("Unexpected native SDK inventory")
for name, source in sources.items():
    if (prefix / name).read_bytes() != source.read_bytes():
        sys.exit("Unexpected native SDK contents: " + name)
expected = b"".join(shader.read_bytes().splitlines(keepends=True)[:21])
if (prefix / notice).read_bytes() != expected or b"THE SOFTWARE." not in expected:
    sys.exit("Missing AMD permission notice")
members = check_output(["llvm-ar", "t", prefix / archive], text=True).splitlines()
if members != [name + ".o" for name in "plan fsr31 validate pass temporal flow generation playback session".split()]:
    sys.exit("Unexpected native SDK archive members")
print("Verified eleven local SDK files and nine archive members")
