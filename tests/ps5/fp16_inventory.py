"""Derive typed FP16 viewer stores from the pinned, reflected FP32 inventory."""
import argparse
import hashlib
from pathlib import Path
import re
import struct

PIN = "af72ead07497de1b3bfab7b62bf0f2d6c0210a0caa0e546406269ea5f882c7d2"
# Binding numbers in the reviewed forward variants, not descriptor indices.
STORES = {
    2: set(range(33, 45)),  # interpolation color pyramid
    10: {32},              # inpainting result
    14: {32},              # interpolation result
    29: {33},              # upscaled output, not internal history at 32
    43: {32},              # RCAS destination
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def specialize(words, targets):
    require(words[0] == 0x07230203, "Expected SPIR-V")
    ops = []
    i = 5
    while i < len(words):
        count = words[i] >> 16
        require(count and i + count <= len(words), "Bad instruction extent")
        ops.append(words[i:i+count])
        i += count

    def instructions(opcode):
        return [o for o in ops if o[0] & 65535 == opcode]

    bindings = {o[1]:o[3] for o in instructions(71) if o[2] == 33}  # OpDecorate Binding
    image, = [o for o in instructions(25) if o[7:9] == [2, 1]]  # storage Rgba32f
    pointer, = [o for o in instructions(32) if o[3] == image[1] and o[2] == 0]
    variables = [o for o in instructions(59) if o[1] == pointer[1]]
    chosen = [o for o in variables if bindings[o[2]] in targets]
    require({bindings[o[2]] for o in chosen} == targets, "Unexpected store layout")
    if len(chosen) == len(variables):
        image[8] = 2  # Rgba16f. The sampled component type stays float32.
    else:
        # Accumulate writes both history and display through one image type.
        # Split the type, its pointer and loads for the display variable only.
        require(targets == {33} and len(variables) == 2, "Unexpected mixed type")
        display, = chosen
        half, ptr = words[3], words[3]+1
        words[3] += 2
        clone = image.copy()
        clone[1], clone[8] = half, 2
        ops.insert(ops.index(pointer), clone)
        ops.insert(ops.index(pointer), [pointer[0], ptr, 0, half])
        display[1] = ptr
        loads = [o for o in instructions(61) if o[3] == display[2]]
        require(len(loads) == 1 and loads[0][1] == image[1], "Unexpected output load")
        loads[0][1] = half
    return words[:5] + [word for op in ops for word in op]


def generate(source, output, modules):
    raw = source.read_bytes()
    require(hashlib.sha256(raw).hexdigest() == PIN, "Unreviewed inventory")
    text = raw.decode("ascii")
    for index, targets in STORES.items():
        def array(kind):
            return text.split(f" {kind}{index}[] = {{",1)[1].split("};",1)[0]

        body = array("code")
        words = specialize([int(w,16) for w in re.findall(r"(0x[0-9a-f]+)u",body)],targets)
        if modules:
            modules.mkdir(exist_ok=True, parents=True)
            (modules / f"fp16-{index}.spv").write_bytes(struct.pack(f"<{len(words)}I",*words))
        emitted = "".join(f"0x{w:x}u," + ("\n" if n%8==7 else "") for n,w in enumerate(words))
        text = text.replace(body,emitted,1)
        layout = [int(x) for x in re.findall(r"\{(\d+),VK_DESCRIPTOR_TYPE_",array("layout"))]
        views = array("formats").split(",")
        require(len(layout) == len(views), "Invalid view count")
        for binding in targets:
            slot = layout.index(binding)
            require(views[slot] == "VK_FORMAT_R32G32B32A32_SFLOAT", "Expected FP32 store")
            views[slot] = "VK_FORMAT_R16G16B16A16_SFLOAT"
        prefix = f" formats{index}[] = {{"
        text = text.replace(prefix+array("formats"),prefix+",".join(views),1)
    output.write_bytes(text.encode("ascii"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--modules", type=Path)
    args = parser.parse_args()
    require(args.source.resolve() != args.output.resolve(), "Preserve FP32 inventory")
    generate(args.source,args.output,args.modules)
