"""Build a local FGNG-compatible LSFG 4.0 native graph pack."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
from tempfile import TemporaryDirectory

from ngp_inventory import PROFILES


KIT_SHA256 = "b1aee484c026cdca44367803bba21fe6f53b50e602eed6c62113cda7fa3cc29d"
DLL_SHA256 = "91bf76c28891de37b93ebf34c21b4f195da518a0a6f69e9f5dd642e04bb0d540"
PACK_NAME = "lsfg4.ngp"
REPORT_NAME = "build.json"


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


def publish(kit, output):
    output.mkdir()
    try:
        for name in (PACK_NAME, REPORT_NAME):
            (kit / name).replace(output / name)
    except OSError:
        for name in (PACK_NAME, REPORT_NAME):
            (output / name).unlink(missing_ok=True)
        output.rmdir()
        raise


def build(args):
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise FileExistsError(f"Output already exists: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)

    with TemporaryDirectory(prefix="lsfg4-", dir=output.parent) as temporary:
        scratch = Path(temporary)
        kit = unpack_kit(args.kit, scratch)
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

        subprocess.run(command, cwd=kit, check=True)
        pack = kit / PACK_NAME
        pack_sha256 = digest(pack)
        if pack_sha256 != PROFILES[args.flow][0]:
            raise ValueError(f"Generated pack does not match the Flow {args.flow} reference")
        report["pack_sha256"] = pack_sha256
        report["pack_bytes"] = pack.stat().st_size
        (kit / REPORT_NAME).write_text(json.dumps(report, indent=2) + "\n", encoding="ascii")
        publish(kit, output)
    return output / PACK_NAME


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit", required=True, type=Path, help="original FGNG v2 kit archive")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--dll", type=Path, help="supported local Lossless.dll (WSL with interop)")
    source.add_argument("--prepared", type=Path, help="kit work directory containing res/ and asm/")
    parser.add_argument("--flow", type=int, choices=sorted(PROFILES), default=33, help="default: 33")
    parser.add_argument("--output", required=True, type=Path, help="new local output directory")
    args = parser.parse_args(argv)
    try:
        pack = build(args)
    except (OSError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    print(f"Verified Flow {args.flow} pack: {pack}")


if __name__ == "__main__":
    main()
