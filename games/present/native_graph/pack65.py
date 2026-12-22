"""Prepare a private Flow 33 variant with a packed PQ scanout store."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
from ngp_inventory import PROFILES


def verified(path, expected):
    data = path.read_bytes()
    if sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected input: {path.name}")
    return data.decode("ascii")


def prepare(kit, out):
    graph = verified(kit / "data/pack_3840x2160_f33.txt", PROFILES[33][1])
    shader = verified(kit / "work/glsl/404.comp",
                      "27ee8d18357f2304f252b13c909c5ac222c4f4dce8fad48756ebebd0b2157d6d")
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
        shader = shader.replace(query, "ivec2(3840,2160)")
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
    print(sha256((out / "flow65.ngp").read_bytes()).hexdigest())


if __name__ == "__main__":
    {"prepare": prepare, "assemble": assemble}[sys.argv[1]](*map(Path, sys.argv[2:]))
