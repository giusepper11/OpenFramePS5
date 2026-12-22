"""Build a local FGNG-compatible LSFG 4.0 native graph pack."""

import argparse
from hashlib import file_digest, sha256
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory

from ngp_inventory import FP16_MODULES, FP16_PACKS, PROFILES
from native_graph.resize50 import resize_manifest


KIT_SHA256 = "b1aee484c026cdca44367803bba21fe6f53b50e602eed6c62113cda7fa3cc29d"
DLL_SHA256 = "91bf76c28891de37b93ebf34c21b4f195da518a0a6f69e9f5dd642e04bb0d540"
PACK_NAME = "lsfg4.ngp"
REPORT_NAME = "build.json"
AUTO_PACKS = {
    2160: PROFILES[33][0],
    1440: "6e72b7d80b61d8fbf9eae27763724c8dfe6c0d9716f20a9b5da9a1538ce91075",
    1080: "531967c99fca9826a633543b87b161e676d99746b6ee50fdb18d7b470fd0fdb6",
}


def digest(path):
    with path.open("rb") as source:
        return file_digest(source, "sha256").hexdigest()


def unpack_kit(archive, scratch):
    with archive.open("rb") as source:
        if file_digest(source, "sha256").hexdigest() != KIT_SHA256:
            raise ValueError("Expected the verified FGNG LSFG 4.0 v2 kit archive")
        source.seek(0)
        with tarfile.open(fileobj=source, mode="r:xz") as kit:
            kit.extractall(scratch, filter="data")
    return scratch / "fgng-lsfg4-kit"


def prepare_work(source, destination):
    for folder, extension in (("res", "bin"), ("asm", "dxbc.asm")):
        (destination / folder).mkdir(parents=True)
        for shader in range(401, 433):
            name = f"RCDATA_{shader}.{extension}"
            shutil.copyfile(source / folder / name, destination / folder / name)


def prepare_hdr_experiment(kit, flow):
    data = kit / "data"
    graph = data / f"pack_3840x2160_f{flow}.txt"
    if digest(graph) != PROFILES[flow][1]:
        raise ValueError("Unexpected 4K graph")
    lines = graph.read_text(encoding="ascii").splitlines()
    for index, line in enumerate(lines):
        if line.startswith("block "):
            fields = line.split()
            block = bytearray.fromhex(fields[1])
            block[12:16] = (1).to_bytes(4, "little")  # H in shader 401
            fields[1] = block.hex()
            lines[index] = " ".join(fields)
        elif line.startswith("image ") and line.split()[-1] in {"newer", "older", "added", "scratch"}:
            lines[index] = line.replace(" rgba8 ", " rgba16f ")
    graph.write_text("\n".join(lines) + "\n", encoding="ascii")

    # Only the scratch copy and final reconstruction write full-resolution color.
    shaders = data / "shaders.txt"
    lines = shaders.read_text(encoding="ascii").splitlines()
    for index, line in enumerate(lines):
        if line.startswith(("401 ", "404 ")):
            lines[index] = line.replace("u0=rgba8", "u0=rgba16f")
    shaders.write_text("\n".join(lines) + "\n", encoding="ascii")
    (data / "packs.sha256").write_text(f"{FP16_PACKS[flow]}  f{flow}\n", encoding="ascii")


def publish(kit, output, names):
    output.mkdir()
    try:
        for name in names:
            (kit / name).replace(output / name)
    except OSError:
        for name in names:
            (output / name).unlink(missing_ok=True)
        output.rmdir()
        raise


def prepare_auto(kit):
    source = kit / "data/pack_3840x2160_f33.txt"
    if digest(source) != PROFILES[33][1]:
        raise ValueError("Unexpected 4K graph")
    packs = []
    for height, expected in AUTO_PACKS.items():
        width = height * 16 // 9
        pack = kit / f"graph{height}.ngp"
        if height == 2160:
            (kit / PACK_NAME).rename(pack)
        else:
            manifest = kit / f"graph{height}.txt"
            manifest.write_bytes(resize_manifest(source, width, height).encode("ascii"))
            subprocess.run([sys.executable, "-I", kit / "tools/ngpack.py", manifest,
                            kit / "work/ngs", pack], cwd=kit, check=True)
        if digest(pack) != expected:
            raise ValueError(f"Generated pack does not match the Flow 33 {width}x{height} reference")
        packs.append(dict(width=width, height=height, pack=pack.name,
                          pack_sha256=expected, pack_bytes=pack.stat().st_size))
    return packs


def build(args):
    auto = args.profile == "auto"
    if auto and (args.flow != 33 or args.experimental_hdr):
        raise ValueError("The auto profile requires Flow 33 SDR")
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise FileExistsError(f"Output already exists: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)

    with TemporaryDirectory(prefix="lsfg4-", dir=output.parent) as temporary:
        scratch = Path(temporary)
        kit = unpack_kit(args.kit, scratch)
        expected = PROFILES[args.flow][0]
        if args.experimental_hdr:
            prepare_hdr_experiment(kit, args.flow)
            expected = FP16_PACKS[args.flow]
        command = ["bash", str(kit / "make-pack.sh"), "--flow", str(args.flow)]
        report = {
            "format": "NGP1",
            "width": 3840,
            "height": 2160,
            "flow": args.flow,
            "kit_sha256": KIT_SHA256,
            "input": "dll" if args.dll else "prepared",
        }
        if args.dll:
            dll = scratch / "Lossless.dll"
            shutil.copyfile(args.dll, dll)
            if digest(dll) != DLL_SHA256:
                raise ValueError("Expected the supported Lossless.dll (file version 3.3.0.0)")
            report["dll_sha256"] = DLL_SHA256
            command.append(str(dll))
        else:
            prepare_work(args.prepared, kit / "work")

        # The kit prints SDR installation instructions that do not apply to FP16.
        subprocess.run(command, cwd=kit, check=True,
                       stdout=subprocess.DEVNULL if args.experimental_hdr or auto else None)
        if auto:
            packs = prepare_auto(kit)
            del report["width"], report["height"]
            report.update(profile="auto", packs=packs)
            (kit / REPORT_NAME).write_text(json.dumps(report, indent=2) + "\n", encoding="ascii")
            publish(kit, output, [*(entry["pack"] for entry in packs), REPORT_NAME])
            return output / REPORT_NAME
        pack = kit / PACK_NAME
        pack_sha256 = digest(pack)
        if pack_sha256 != expected:
            raise ValueError(f"Generated pack does not match the Flow {args.flow} reference")
        report["pack_sha256"] = pack_sha256
        report["pack_bytes"] = pack.stat().st_size
        names = [REPORT_NAME]
        if args.experimental_hdr:
            spv = kit / "work/spv"
            modules = b"".join((spv / f"{i}.spv").read_bytes() for i in range(401, 433))
            if sha256(modules).hexdigest() != FP16_MODULES:
                raise ValueError("Unexpected experimental SPIR-V inventory")
            pack = pack.rename(kit / "lsfg4-fp16.ngp")
            report.update(experimental_hdr=True, color_format="rgba16f", h=1,
                          modules_sha256=FP16_MODULES)
            for name in ("401.spv", "404.spv"):
                (spv / name).rename(kit / name)
                names.append(name)
        (kit / REPORT_NAME).write_text(json.dumps(report, indent=2) + "\n", encoding="ascii")
        publish(kit, output, [pack.name, *names])
    return output / pack.name


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit", required=True, type=Path, help="original FGNG v2 kit archive")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--dll", type=Path, help="supported local Lossless.dll (WSL with interop)")
    source.add_argument("--prepared", type=Path, help="kit work directory containing res/ and asm/")
    parser.add_argument("--flow", type=int, choices=sorted(PROFILES), default=33, help="default: 33")
    parser.add_argument("--profile", choices=("auto",), help="build the three Flow 33 SDR size tiers")
    parser.add_argument("--output", required=True, type=Path, help="new local output directory")
    parser.add_argument("--experimental-hdr", action="store_true",
                        help="4K FP16 graph with H=1 for synthetic HDR tests (requires FP16 surfaces)")
    args = parser.parse_args(argv)
    try:
        pack = build(args)
    except (OSError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    print(f"Verified Flow 33 auto profile: {pack}" if args.profile == "auto"
          else f"Verified Flow {args.flow} pack: {pack}")


if __name__ == "__main__":
    main()
