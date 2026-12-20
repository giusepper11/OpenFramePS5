"""Bake the local AMD Hangar into OPS1 plus rigid animation tracks."""
import json
from pathlib import Path
import struct
import sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sponza"))
from pack import solid, transform, require

root, output = map(Path, sys.argv[1:])
doc = json.loads((root / "Hangar_1105.gltf").read_text())
raw = (root / "Hangar_1105.bin").read_bytes()


def read(i):
    a = doc["accessors"][i]
    v = doc["bufferViews"][a["bufferView"]]
    t = np.dtype({5126:"<f4", 5125:"<u4", 5123:"<u2", 5121:"u1"}[a["componentType"]])
    k = {"SCALAR":1, "VEC2":2, "VEC3":3, "VEC4":4}[a["type"]]
    return np.ndarray((a["count"], k), t, raw, v.get("byteOffset", 0)+a.get("byteOffset", 0),
                      (v.get("byteStride", k*t.itemsize), t.itemsize))


def mips(tex, default):
    data = {}
    if tex:
        uri = doc["images"][doc["textures"][tex["index"]]["source"]]["uri"]
        require(Path(uri).name == uri, "expected local DDS")
        with (root / uri).open("rb") as f:
            header = f.read(148)
            h,w = struct.unpack_from("<II", header, 12)
            require(header[:4] == b"DDS " and struct.unpack_from("<I",header,128)[0] in (98,99), uri)
            for _ in range(struct.unpack_from("<I",header,28)[0]):
                x,y = max(1,w//4),max(1,h//4)
                blocks = np.frombuffer(f.read(x*y*16), "V16").reshape(y,x)
                if min(w,h) <= 512:
                    n = min(x,y)
                    data[min(w,h)] = blocks[::y//n,::x//n].tobytes()
                w,h = max(1,w//2), max(1,h//2)
    return [data.get(s, data.get(1,solid(default))*max(1,s//4)**2) for s in (512>>i for i in range(10))]


frames = 300
times = np.arange(frames)/30
tracks = {}
anim = doc["animations"][0]
for ch in anim["channels"]:
    target = ch["target"]
    key = target["path"]
    sampler = anim["samplers"][ch["sampler"]]
    ts = read(sampler["input"]).ravel()
    values = read(sampler["output"]).astype(float)
    if key == "rotation":
        signs = np.sum(values[1:]*values[:-1], axis=1)
        values[1:] *= np.cumprod(np.where(signs<0,-1,1))[:,None]
    result = np.stack([np.interp(times,ts,col) for col in values.T], axis=1)
    if key == "rotation":
        result /= np.linalg.norm(result,axis=1)[:,None]
    tracks.setdefault(target["node"],{})[key] = result

groups = {0:[]}
poses = {}
matrices = {0:np.broadcast_to(np.eye(4),(frames,4,4))}


def visit(i, parent, group):
    node = doc["nodes"][i]
    local = transform(node)
    if i in tracks:
        local = np.stack([transform(dict(node, **{k:v[j] for k,v in tracks[i].items()}))
                          for j in range(frames)])
    world = parent @ local
    m = world[0]
    if i in tracks and not np.allclose(world,m):
        group = i+1
        matrices[group] = world @ np.linalg.inv(m)
    if "camera" in node:
        poses[node["camera"]] = [*m[:3,3], *(-m[:3,2]/np.linalg.norm(m[:3,2])), 1.04, 0]
    if "mesh" in node:
        for p in doc["meshes"][node["mesh"]]["primitives"]:
            a = p["attributes"]
            pos = read(a["POSITION"]) @ m[:3,:3].T + m[:3,3]
            n = read(a["NORMAL"]) @ np.linalg.inv(m[:3,:3])
            n /= np.maximum(np.linalg.norm(n,axis=1)[:,None],1e-8)
            v = np.column_stack((pos,n,read(a["TEXCOORD_0"]),np.full(len(n),p["material"])))
            groups.setdefault(group,[]).append((v,read(p["indices"]).astype("<u4")))
    for child in node.get("children",[]):
        visit(child,world,group)


for i in doc["scenes"][doc.get("scene",0)]["nodes"]:
    visit(i,matrices[0],0)
vertices,indices,counts = [],[],[]
base = 0
for batch in groups.values():
    counts.append(sum(i.size for _,i in batch))
    for v,i in batch:
        vertices.append(v)
        indices.append(i+base)
        base += len(v)
materials = doc["materials"]
print(base,counts,poses,flush=True)
require(len(groups)<=64 and sum(counts)<2**24, "scene exceeds instance limits")
with output.open("wb") as f:
    f.write(struct.pack("<8I",0x3153504f,2,base,sum(counts),len(materials),512,6,10))
    np.array([poses[i] for i in (1,0,2,3,4,1)],"<f4").tofile(f)
    np.concatenate(vertices).astype("<f4").tofile(f)
    np.concatenate(indices).astype("<u4").tofile(f)
    for channel in range(3):
        layers = []
        for mat in materials:
            p = mat.get("pbrMetallicRoughness",{})
            tex = [p.get("baseColorTexture"),mat.get("normalTexture"),p.get("metallicRoughnessTexture")][channel]
            fallback = [tuple(int(255*x) for x in p.get("baseColorFactor",[1]*3)[:3]),
                        (128,128,255),(255,int(255*p.get("roughnessFactor",1)),int(255*p.get("metallicFactor",1)))][channel]
            layers.append(mips(tex,fallback))
        for level in zip(*layers):
            f.write(b"".join(level))
    np.array([len(groups),frames,*counts],"<u4").tofile(f)
    np.stack([matrices[k][:,:3,:] for k in groups],axis=1).astype("<f4").tofile(f)
