"""Compile verified NGP1 tables and matching private SPIR-V into a local header."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
from sys import argv

PACK = "7c1cb46ecbb12c69514cc63f604bc85f57874dc9d04cfa45336556fa05df9a80"
GRAPH = "b9d8fb45bc7b79fe2e4089716be265d90a4ceb229d084ca25aac50e60b6ec77b"
PROFILES = {
    50: (PACK, GRAPH),
    33: ("2208c528f2a3ac5ab8f57bf0b6d609a645f12ddcd3d458560a2a098ea694603d",
         "6295f16cb85109c80cd5265646041b47d383a7ebdebcc095fdf5e9fb1df32976"),
    25: ("fc3bd9491dc22151fab0c4b1190567c445bd346669edc6ae3c355e52aee9f70a",
         "c88344c96700dc1b546266ac2a248d21d23ec3fd55b84fa4bea6d48385ebbd4f"),
}
MODULES = "061393d2c2fd7f2b6e5e80d9806590b4adf902ed98efbf58828067b8ccc0ce15"
FP16_PACKS = {
    25: "a18952b21d27f28606737359f3b08c7fb6c36befe24ba4c4772500e4d8d28f17",
    33: "0721af37d9099123c96da2f76a27a8aac6fbd65f45837ce86fbf7f7aefc9d131",
    50: "3fb1215cf02404577bd6104f1452e3c80d0152c5225ab36c9ae75068e745162b",
}
FP16_MODULES = "8619549cd47cb3f33a21e6a9318d0a310afb4d20a861eae789d08b731f7d5937"


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def cs_entry(data):
    # The common OpenFrame pipeline builder requests CS. Rename only OpEntryPoint.
    words = list(unpack_from(f"<{len(data)//4}I", data))
    i = 5
    while i < len(words):
        count = words[i] >> 16
        require(count > 0, "Invalid SPIR-V")
        if words[i] & 65535 == 15:
            require(words[i+1] == 5 and words[i+3:i+5] == [0x6e69616d, 0], "Expected compute main")
            words[i] -= 65536
            words[i+3:i+5] = [0x5343]
            return words
        i += count
    raise SystemExit("No compute entry")


def generate(kit, flow=50, path=None, fp16=None):
    pack = (path or kit / "lsfg4.ngp").read_bytes()
    graph = (kit / f"data/pack_3840x2160_f{flow}.txt").read_bytes()
    expected, manifest = PROFILES[flow]
    if fp16:
        expected = FP16_PACKS[flow]
    require(sha256(pack).hexdigest() == expected, f"Expected the verified 4K flow-{flow} NGP")
    require(sha256(graph).hexdigest() == manifest, "Unknown shader order")
    suffix = "" if flow == 50 else f"_{flow}"
    order = [int(row.split()[2].split(".")[0]) for row in graph.decode().splitlines()
             if row.startswith("shader ")]
    modules = {i: (kit / f"work/spv/{i}.spv").read_bytes() for i in range(401, 433)}
    if fp16:
        for ident in (401, 404):
            modules[ident] = (fp16 / f"{ident}.spv").read_bytes()
    require(sha256(b"".join(modules.values())).hexdigest() == (FP16_MODULES if fp16 else MODULES),
            "SPIR-V inventory mismatch")
    h = unpack_from("<24I", pack)
    require(h[4:7] == (3840, 2160, 2) and h[9] == len(order) == 32, "Unexpected shape")
    require(h[17] == 32 and h[19] == 20, "Unexpected parameter block")
    lines = ["/* Private local build artifact. Do not distribute. */"]

    def table(name, rows):
        lines.append(f"static const struct {name} {name}s{suffix}[]={{")
        for row in rows:
            lines.append("    {" + ",".join(map(str, row)) + "},")
        lines.append("};")

    def words(name, values):
        lines.append(f"static const uint32_t {name}[]={{")
        for i in range(0, len(values), 12):
            lines.append(",".join(hex(v) for v in values[i:i+12]) + ",")
        lines.append("};")

    def records(index, fmt, stride):
        return [unpack_from("<"+fmt, pack, h[index+1]+stride*i) for i in range(h[index])]

    images = records(7, "HHBB", 8)
    lists = records(11, "BBxxII", 12)
    passes = records(13, "HHHHI", 12)
    bindings = records(15, "BBBBH", 8)
    require([(a, b) for a, b, _, _ in lists] == [(0, 0), (1, 0), (0, 1), (1, 1)], "List order")
    layouts = {}
    for shader, _, _, count, first in passes:
        slots = bindings[first:first+count]
        layout = [(n, kind) for n, kind, _, _, _ in slots]
        require(layouts.setdefault(shader, layout) == layout and count <= 32, "Inconsistent shader layout")
        require(all(not nearest for _, _, _, nearest, _ in slots), "Unexpected filter")
    table("ng_image", images)
    table("ng_list", lists)
    table("ng_step", passes)
    table("ng_slot", bindings)
    words("ng_block"+suffix, unpack_from("<8I", pack, h[18]))
    if flow == 50:
        for ident in order:
            words(f"module_{ident}", cs_entry(modules[ident]))
    table("ng_module", [(f"module_{i}", f"sizeof module_{i}") for i in order])
    return "\n".join(lines)+"\n"


if __name__ == "__main__":
    require(len(argv) in (3, 5), "usage: ngp_inventory.py KIT OUTPUT_HEADER [PACK33 PACK25]")
    kit = Path(argv[1])
    if len(argv) == 5 and argv[3] == "--hdr-experiment":
        header = "#define LAB_HDR_EXPERIMENT 1\n"
        for flow in (50, 33, 25):
            folder = Path(argv[4]) / str(flow)
            header += generate(kit, flow, folder / "lsfg4-fp16.ngp", folder)
    else:
        header = generate(kit)
        for flow, path in zip((33, 25), argv[3:]):
            header += generate(kit, flow, Path(path))
    Path(argv[2]).write_text(header, encoding="ascii")
