"""Validate the local title identity and the homebrew container round trip."""
import json
import os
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
elif sys.argv[4:] in (["lab-hangar"], ["lab-sponza"], ["lab-sponza-hangar-slot"]):
    hangar = sys.argv[4] == "lab-hangar"
    hangar_slot = hangar or sys.argv[4] == "lab-sponza-hangar-slot"
    identity = (("PPSA99321", "OPENFRAMELABHANG", "Present Lab 4 - Hangar RT") if hangar_slot else
                ("PPSA99322", "OPENFRAMELABSPON", "Present Lab 4 - Sponza"))
    notice = app / "licenses" / ("Hangar.md" if hangar else "Sponza.txt")
    if os.environ.get("OF_NATIVE_LAB") == "76":
        identity = ("PPSA99320", "OPENFRAMEPRESENT", "OpenFrame Present Lab")
    if not (app / "scene.bin").stat().st_size or not notice.stat().st_size:
        raise SystemExit("Missing viewer asset or credit")
elif sys.argv[4:] == ["present"]:
    identity = ("PPSA99320", "OPENFRAMEPRESENT", "OpenFrame Present Lab")
elif sys.argv[4:] not in ([], ["probe"]):
    raise SystemExit("Unexpected profile")
title, content, name = identity
param = json.loads((app / "sce_sys/param.json").read_text(encoding="utf-8"))
if sys.argv[4:] == ["lab-hangar"] and os.environ.get("OF_SURFACE63") == "1":
    name = "Present Lab 63 - Vulkan HDR"
    if not param["attribute"] & 0x20000000:
        raise SystemExit("Missing HDR attribute")
if sys.argv[4:] in (["lab-hangar"], ["lab-sponza-hangar-slot"]) and os.environ.get("OF_NATIVE_LAB") == "64":
    lab = 72 if os.environ.get("OF_SDK72") else 69 if os.environ.get("OF_ASYNC69") else 68 if os.environ.get("OF_SCENE68") else 64
    name = "Present Lab 72 - SDK" if lab == 72 else f"Present Lab {lab} - AGC HDR"
    if not param["attribute"] & 0x20000000:
        raise SystemExit("Missing HDR attribute")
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
