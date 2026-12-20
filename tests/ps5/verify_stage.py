"""Validate the local title identity and the homebrew container round trip."""
import json
import struct
import sys
from pathlib import Path

app, linked, extracted = map(Path, sys.argv[1:4])
identity = ("PPSA99317", "OPENFRAMERADVPRO", "OpenFrame RADV Probe")
if sys.argv[4:] == ["hangar"]:
    identity = ("PPSA99319", "OPENFRAMEHANGAR1", "OpenFrame Hangar RT")
    if not (app / "scene.bin").stat().st_size or not (app / "licenses/Hangar.md").is_file():
        raise SystemExit("Missing Hangar scene or credit")
elif sys.argv[4:] == ["sponza"]:
    identity = ("PPSA99318", "OPENFRAMESPONZA1", "OpenFrame Sponza")
    if not (app / "scene.bin").stat().st_size:
        raise SystemExit("Empty Sponza scene")
elif sys.argv[4:] not in ([], ["probe"]):
    raise SystemExit("Unexpected profile")
title, content, name = identity
param = json.loads((app / "sce_sys/param.json").read_text(encoding="utf-8"))
if (param["titleId"] != app.name or app.name != title
        or param["contentId"] != f"UP9000-{app.name}_00-{content}"
        or param["conceptId"] != app.name[4:]
        or param["localizedParameters"]["en-US"]["titleName"] != name):
    raise SystemExit("Unexpected application identity")

original = linked.read_bytes()
actual = extracted.read_bytes()
if actual != original:
    # The pinned SELF writer omits the final non-loadable SIE build ID.
    # Accept only that exact PT_NOTE being zero-filled on extraction.
    offset = struct.unpack_from("<Q", original, 32)[0]
    stride, count = struct.unpack_from("<HH", original, 54)
    end = len(original) - 24
    note = False
    for index in range(count):
        kind, _, start, _, _, size, _, _ = struct.unpack_from(
            "<II6Q", original, offset + index * stride)
        if kind == 1 and start + size > end:
            raise SystemExit("Unexpected loadable content at end of ELF")
        if (kind, start, size) == (4, end, 24):
            note = True
    if (not note or original[end:end + 16] != struct.pack("<III4s", 4, 8, 3, b"SIE\0")
            or actual != original[:end] + bytes(24)):
        raise SystemExit("Unexpected ELF content after extraction")
    print("Verified ELF except for the omitted non-loadable SIE build ID")
