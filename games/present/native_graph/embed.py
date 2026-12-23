"""Embed verified private graph packs for the selected lab or SDK."""
from hashlib import sha256
from pathlib import Path
import sys
import os
import subprocess

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ngp_inventory import FP16_PACKS, PROFILES

kit, out = map(Path, sys.argv[1:])
packs = {flow: (kit / "lsfg4.ngp" if flow == 50 else out / f"flow{flow}.ngp", digest)
         for flow, (digest, _) in PROFILES.items()}
if os.getenv("OF_NATIVE_LAB") == "60":
    packs = {}
if os.getenv("OF_NATIVE_LAB") == "64":
    packs = {33: (Path(os.environ["OF_HDR_PACKS"]) / "33/lsfg4-fp16.ngp", FP16_PACKS[33])}
    if os.getenv("OF_COMPACT65") == "1":
        packs = {33: (out / "flow65.ngp",
                      "3342ef7d1ebd88e12280baf5a08f8272567c49ac313d60122febfe144a9bf668")}
        if os.getenv("OF_SDK72") == "1":
            from build_lsfg4 import AUTO_PACKS
            hdr = {
                1080: "197b9214c1cabc8631768ef68ffbab9157602e3da43fe8b0afc6afa952a0645f",
                1440: "398aad0665aa3e7896a9c6eca72c7e6276b82709fbce44a337fcc41acb5d0413",
                2160: "c89be58547b1a536d2db50760f4dde2b19797dc55707a36b5ff9558a3962fd25",
            }
            sdr = {
                1080: "fcba4eb5710ed6ae3fe4cf956576effbe7f86d7c5fdc2e4b57a11c0aa2361b3f",
                1440: "fe02cbac868a9e3394ee46ee6e17f9af2df7e60f75a35a02563958cc58090cd7",
                2160: "0a4ab65ebcf5d25abf1a4932c5698e2578847a26e890bcc9057642b55575703a",
            }
            for height, digest in AUTO_PACKS.items():
                folder = out / f"profile{height}"
                packs[f"sdr{height}"] = folder / "parallel.ngp", sdr[height]
                packs[33 if height == 2160 else f"hdr{height}"] = folder / "parallel_hdr.ngp", hdr[height]
                if height == 1080:
                    if os.getenv("OF_COMPARE74") == "1":
                        packs["reference74"] = folder / "sdr.ngp", digest
                    packs["sdr1080f50"] = (folder / "parallel50.ngp",
                        "c7c2419c4363acb486a6461a0cdf608f8fd32183fffb6d7f69f7e5c0aba7c3aa")
elif os.getenv("OF_AUTO51"):
    from build_lsfg4 import AUTO_PACKS
    for height, expected in AUTO_PACKS.items():
        name = f"graph{height}.ngp"
        data = (Path(os.environ["OF_AUTO51"]) / name).read_bytes()
        if sha256(data).hexdigest() != expected:
            raise SystemExit(f"Unverified auto profile at {height}p")
        (out / name).write_bytes(data)
        packs[33 if height == 2160 else height] = out / name, expected
elif os.getenv("OF_GRAPH50") == "1":
    from resize50 import resize_manifest
    source = kit / "data/pack_3840x2160_f33.txt"
    if sha256(source.read_bytes()).hexdigest() != PROFILES[33][1]:
        raise SystemExit("Unexpected graph template")
    for height, digest in [
        (1080, "531967c99fca9826a633543b87b161e676d99746b6ee50fdb18d7b470fd0fdb6"),
        (1440, "6e72b7d80b61d8fbf9eae27763724c8dfe6c0d9716f20a9b5da9a1538ce91075"),
    ]:
        manifest = out / f"graph{height}.txt"
        pack = out / f"graph{height}.ngp"
        manifest.write_bytes(resize_manifest(source, height * 16 // 9, height).encode("ascii"))
        subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", manifest,
                        kit / "work/ngs", pack], check=True)
        packs[height] = pack, digest
with (out / "agc_private.h").open("x", encoding="ascii") as header:
    for flow, (path, digest) in packs.items():
        data = path.read_bytes()
        if sha256(data).hexdigest() != digest:
            raise SystemExit(f"Unverified AGC flow {flow}")
        print(f"static const unsigned char pack{flow}[] __attribute__((aligned(16)))={{", file=header)
        for i in range(0, len(data), 32):
            print(",".join(map(str, data[i:i+32])) + ",", file=header)
        print("};", file=header)
