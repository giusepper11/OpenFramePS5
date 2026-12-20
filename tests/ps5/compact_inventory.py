"""Narrow the pinned FP16 viewer's optical flow luma storage to R16_UINT."""
import argparse
import hashlib
from pathlib import Path
import re
import struct

PIN = "987bc8ad5542bb1c3bffeeb19493668d0d1be9910177ae63823f655bd3ab702b"
# Descriptor indices of current and/or previous luma in each reviewed shader.
LUMA = {22: range(7), 23: (0, 1), 26: (0,), 27: (1,), 28: (0, 1)}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def narrow_storage(words):
    # Only prepare and pyramid bind luma as a storage image. Their only
    # R32ui storage type is luma. Sampled image types stay format-agnostic.
    require(words[0] == 0x07230203, "Expected SPIR-V")
    changes = 0
    i = 5
    while i < len(words):
        count, opcode = words[i] >> 16, words[i] & 65535
        require(count and i + count <= len(words), "Invalid instruction")
        if opcode == 25 and words[i+7:i+9] == [2, 33]:  # OpTypeImage R32ui
            words[i+8] = 38  # R16ui, still read and written using uint32
            changes += 1
        i += count
    require(changes == 1, "Unexpected luma storage type count")
    words[5:5] = [2 << 16 | 17, 49]  # OpCapability StorageImageExtendedFormats
    return words


def generate(source, output, modules):
    raw = source.read_bytes()
    require(hashlib.sha256(raw).hexdigest() == PIN, "Expected pinned FP16 inventory")
    text = raw.decode("ascii")
    for index, slots in LUMA.items():
        prefix = f" formats{index}[] = {{"
        original = text.split(prefix, 1)[1].split("};", 1)[0]
        formats = original.split(",")
        for slot in slots:
            require(formats[slot] == "VK_FORMAT_R32_UINT", "Unexpected luma format")
            formats[slot] = "VK_FORMAT_R16_UINT"
        text = text.replace(prefix + original, prefix + ",".join(formats), 1)
        if index in (22, 27):
            prefix = f" code{index}[] = {{"
            body = text.split(prefix, 1)[1].split("};", 1)[0]
            words = narrow_storage([int(v, 16) for v in re.findall(r"(0x[0-9a-f]+)u", body)])
            if modules:
                modules.mkdir(exist_ok=True, parents=True)
                (modules / f"compact-{index}.spv").write_bytes(struct.pack(f"<{len(words)}I", *words))
            code = "".join(f"0x{v:x}u," + ("\n" if n % 8 == 7 else "") for n, v in enumerate(words))
            text = text.replace(prefix + body, prefix + code, 1)
    output.write_bytes(text.encode("ascii"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--modules", type=Path)
    args = parser.parse_args()
    require(args.source.resolve() != args.output.resolve(), "Preserve FP16 inventory")
    generate(args.source, args.output, args.modules)
