"""Prepare private SDR graphs and a Flow 33 variant with packed PQ output."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import re

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
from ngp_inventory import PROFILES


def verified(path, expected):
    data = path.read_bytes()
    if sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected input: {path.name}")
    return data.decode("ascii")


def split_scratch(graph):
    """Separate independent motion chains without changing their math."""
    lines = graph.splitlines()
    images = {row.split()[1]: row for row in lines if row.startswith("image ")}
    copies = {}
    lane = None
    written = set()
    for i, row in enumerate(lines):
        if row.startswith("pass "):
            match = re.fullmatch(r"[ACK](\d+)\.(A|B|C|D|EG|FH)\.L\d+", row.partition("#")[2].strip())
            lane = None
            if match:
                if match[1] == "1":
                    written.clear()
                lane = {"B": "B", "FH": "B", "C": "C", "D": "D"}.get(match[2])
        if not row.startswith("bind "):
            continue
        fields = row.split()
        if fields[2] == "block" or not fields[3].startswith(("TMP[", "SINK")):
            continue
        name = fields[3]
        if lane:
            if fields[2] == "read" and name not in written:
                raise ValueError(f"Nonlocal temporary read: {row}")
            if fields[2] == "write":
                written.add(name)
            alias = lane + "_" + name
            copies[alias] = images[name].replace(name, alias)
            fields[3] = alias
            lines[i] = " ".join(fields)
    if not copies or len(images) + len(copies) > 512:
        raise ValueError("Unexpected motion scratch count")
    start = next(i for i, row in enumerate(lines) if row.startswith("list "))
    lines[start:start] = copies.values()
    return "\n".join(lines) + "\n"


def prepare(kit, out, height=None):
    from resize50 import resize_manifest
    include_sdr = height is not None
    height = height or 2160
    width = height * 16 // 9
    graph = verified(kit / "data/pack_3840x2160_f33.txt", PROFILES[33][1])
    shader = verified(kit / "work/glsl/404.comp",
                      "27ee8d18357f2304f252b13c909c5ac222c4f4dce8fad48756ebebd0b2157d6d")
    if height != 2160:
        graph = resize_manifest(kit / "data/pack_3840x2160_f33.txt", width, height)
    if include_sdr:
        manifest = out / "sdr.txt"
        manifest.write_bytes(graph.encode("ascii"))
        subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", manifest,
                        kit / "work/ngs", out / "sdr.ngp"], check=True)
        jobs = [("parallel", graph)]
        if height == 1080:
            source50 = kit / "data/pack_3840x2160_f50.txt"
            verified(source50, PROFILES[50][1])
            graph50 = resize_manifest(source50, width, height, flow=50)
            jobs.append(("parallel50", graph50))
        for name, template in jobs:
            manifest = out / f"{name}.txt"
            manifest.write_bytes(split_scratch(template).encode("ascii"))
            subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", manifest,
                            kit / "work/ngs", out / f"{name}.ngp"], check=True)
    lines = graph.splitlines()
    for i, line in enumerate(lines):
        if line.startswith("block "):
            fields = line.split()
            data = bytearray.fromhex(fields[1])
            data[12:16] = (1).to_bytes(4, "little")
            fields[1] = data.hex()
            lines[i] = " ".join(fields)
        elif line.startswith("image ") and line.split()[-1] in ("older", "newer"):
            lines[i] = line.replace(" rgba8 ", " rgba16f ")
    # Scratch is write-only. Reuse the retired midpoint tile surface.
    (out / "flow65.txt").write_text("\n".join(lines) + "\n", encoding="ascii")
    if include_sdr:
        (out / "parallel_hdr.txt").write_bytes(split_scratch("\n".join(lines) + "\n").encode("ascii"))
    old = "imageStore(u0, p, v);"
    if shader.count(old) != 1:
        raise ValueError("Expected one reconstruction store")
    # Round to the same binary16 precision as the separate conversion pass.
    pq = (here.parent / "pq63.glsl").read_text(encoding="ascii")
    helper = """
vec4 packed65(vec4 v) {
    vec3 rgb = vec3(unpackHalf2x16(packHalf2x16(v.rg)),
                    unpackHalf2x16(packHalf2x16(v.ba)).x);
    return unpackUnorm4x8(encodePQ(rgb));
}
"""
    shader = shader.replace(old, "imageStore(u0, p, packed65(v));")
    for query in ("imageSize(u0)", "textureSize(t0_s0, 0)"):
        shader = shader.replace(query, f"ivec2({width},{height})")
    at = shader.index("void dx_store_u0")
    (out / "packed65.comp").write_text(shader[:at] + pq + helper + shader[at:], encoding="ascii")


def assemble(kit, out):
    import shutil
    modules = out / "modules65"
    modules.mkdir()
    for number in range(401, 433):
        name = f"{number}.ngs"
        src = out / "packed65.ngs" if number == 404 else kit / "work/ngs" / name
        shutil.copyfile(src, modules / name)
    subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", out / "flow65.txt",
                    modules, out / "flow65.ngp"], check=True)
    if (out / "parallel_hdr.txt").exists():
        subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", out / "parallel_hdr.txt",
                        modules, out / "parallel_hdr.ngp"], check=True)
    print(sha256((out / "flow65.ngp").read_bytes()).hexdigest())


if __name__ == "__main__":
    kit, out = map(Path, sys.argv[2:4])
    if sys.argv[1] == "prepare":
        prepare(kit, out, int(sys.argv[4]) if len(sys.argv) == 5 else None)
    else:
        assemble(kit, out)
