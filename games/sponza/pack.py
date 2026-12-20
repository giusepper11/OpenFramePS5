"""Pack AMD's local MainSponza.gltf and its original BC7 mipmaps (NumPy)."""
import argparse
import json
from pathlib import Path
import struct

import numpy as np


def require(ok, message):
    if not ok:
        raise ValueError(message)


def solid(rgb):
    # BC7 mode 6 with identical endpoints. The shared endpoint parity
    # is odd so that alpha is 255, with at most one unit of RGB error.
    bits = 1 << 6
    for i, value in enumerate((*rgb, 255)):
        bits |= (value >> 1) * 129 << (7 + 14*i)
    return (bits | (3 << 63)).to_bytes(16, "little")


def material_mips(folder, doc, tex, channel, fallback):
    sizes = [max(4, 1024 >> n)**2 for n in range(11)]
    if tex is None:
        return [solid(fallback) * (size // 16) for size in sizes]
    uri = doc["images"][doc["textures"][tex["index"]]["source"]]["uri"]
    require(Path(uri).name == uri and uri.endswith(".dds"), "invalid DDS path")
    with (folder / uri).open("rb") as f:
        header = f.read(148)
        require(len(header) == 148 and header[:4] == b"DDS " and header[84:88] == b"DX10"
                and struct.unpack_from("<II", header, 12) == (2048, 2048)
                and struct.unpack_from("<I", header, 28)[0] == 12, f"unexpected DDS {uri}")
        fmt, dimension, flags, array = struct.unpack_from("<4I", header, 128)
        require(dimension == 3 and array == 1 and not flags & 4
                and (fmt == 98 or (channel == 0 and fmt == 99)), f"expected BC7 {uri}")
        f.seek(2048**2, 1)  # Skip only the 2048 level, 16 bytes per 4x4 block.
        levels = [f.read(size) for size in sizes]
        require([len(level) for level in levels] == sizes and not f.read(1), f"bad mip chain {uri}")
        return levels


def transform(node):
    require("matrix" not in node, "expected TRS nodes")
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    cross = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    local = np.eye(4)
    local[:3, :3] = (np.eye(3) + 2 * (w * cross + cross @ cross)) * node.get("scale", 1)
    local[:3, 3] = node.get("translation", 0)
    return local


def pack(folder, target):
    doc = json.loads((folder / "MainSponza.gltf").read_bytes())
    data = (folder / "MainSponza.bin").read_bytes()
    require(len(data) == doc["buffers"][0]["byteLength"], "wrong geometry size")
    require(len(doc["materials"]) == 33 and len(doc["cameras"]) == 6, "unexpected scene")

    def array(i, kind):
        a = doc["accessors"][i]
        v = doc["bufferViews"][a["bufferView"]]
        dtype = {5126: "<f4", 5123: "<u2", 5125: "<u4"}[a["componentType"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[kind]
        require(a["type"] == kind and not a.get("byteOffset") and not v.get("byteStride")
                and v["buffer"] == 0 and (kind == "SCALAR") == (dtype != "<f4"),
                "expected dense MainSponza accessor")
        n = a["count"] * width
        require(n * np.dtype(dtype).itemsize == v["byteLength"], "bad buffer view")
        return np.frombuffer(data, dtype, n, v.get("byteOffset", 0)).reshape(-1, width)

    vertices, indices, cameras, seen = [], [], {}, set()
    nv = 0

    def visit(i, parent):
        nonlocal nv
        require(i not in seen, "duplicate node")
        seen.add(i)
        node = doc["nodes"][i]
        world = parent @ transform(node)
        linear = world[:3, :3]
        pos = world[:3, 3]
        if "camera" in node:
            k = node["camera"]
            direction = -linear[:, 2]
            cameras[k] = [*pos, *(direction / np.linalg.norm(direction)),
                          doc["cameras"][k]["perspective"]["yfov"], 0]
        if "mesh" in node:
            for prim in doc["meshes"][node["mesh"]]["primitives"]:
                attrs = prim["attributes"]
                xyz = array(attrs["POSITION"], "VEC3")
                normal = array(attrs["NORMAL"], "VEC3") @ np.linalg.inv(linear)
                uv = array(attrs["TEXCOORD_0"], "VEC2")
                idx = array(prim["indices"], "SCALAR").ravel()
                layer = prim["material"]
                require(prim.get("mode", 4) == 4 and len(idx) % 3 == 0
                        and idx.max() < len(xyz) and 0 <= layer < 33, "bad triangle list")
                normal /= np.linalg.norm(normal, axis=1, keepdims=True)
                block = np.column_stack((xyz @ linear.T + pos, normal, uv,
                                         np.full(len(xyz), layer))).astype("<f4")
                require(np.isfinite(block).all(), "invalid vertex")
                vertices.append(block)
                indices.append(idx.astype("<u4") + nv)
                nv += len(xyz)
        for child in node.get("children", []):
            visit(child, world)

    for i in doc["scenes"][doc.get("scene", 0)]["nodes"]:
        visit(i, np.eye(4))
    ni = sum(len(block) for block in indices)
    require(nv == 3233440 and ni == 17211768, "unexpected Sponza geometry")
    poses = np.array([cameras[i] for i in range(6)], dtype="<f4")
    require(np.isfinite(poses).all(), "invalid camera")
    with target.open("wb") as f:
        f.write(struct.pack("<8I", 0x3153504f, 2, nv, ni, 33, 1024, 6, 11))
        poses.tofile(f)
        for block in vertices + indices:
            block.tofile(f)
        for channel in range(3):
            layers = []
            for material in doc["materials"]:
                pbr = material["pbrMetallicRoughness"]
                rgb = pbr.get("baseColorFactor", [1, 1, 1])[:3]
                color = tuple(round(c ** (1 / 2.2) * 255) for c in rgb)
                params = (0, round(255*pbr.get("roughnessFactor", 1)),
                          round(255*pbr.get("metallicFactor", 1)))
                binding = (pbr.get("baseColorTexture"), material.get("normalTexture"),
                           pbr.get("metallicRoughnessTexture"))[channel]
                default = (color, (128, 128, 255), params)[channel]
                layers.append(material_mips(folder, doc, binding, channel, default))
            for mip in zip(*layers, strict=True):
                f.writelines(mip)
    print(f"{nv} vertices, {ni // 3} triangles, {target.stat().st_size} bytes")
    print(poses)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene_folder", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    pack(args.scene_folder, args.output)
