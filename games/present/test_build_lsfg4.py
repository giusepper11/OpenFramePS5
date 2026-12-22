"""Synthetic builder tests with a small kit substitute and no vendor assets."""

from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import subprocess
import tarfile
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import build_lsfg4 as builder


class LocalBuilderTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        kit = self.root / "source kit"
        kit.mkdir()
        self.archive = self.root / "kit archive.tar.xz"
        script = kit / "make-pack.sh"
        script.write_text(
            'set -eu\n'
            'test "$1" = --flow\n'
            'if [[ $# == 3 ]]; then\n'
            '    test "$(cat "$3")" = "synthetic DLL"\n'
            'else\n'
            '    test -f work/res/RCDATA_401.bin\n'
            '    test -f work/asm/RCDATA_432.dxbc.asm\n'
            'fi\n'
            'printf "synthetic flow %s\\n" "$2" > lsfg4.ngp\n',
            encoding="ascii",
        )
        with tarfile.open(self.archive, "w:xz") as archive:
            archive.add(kit, arcname="fgng-lsfg4-kit")

        self.work = self.root / "prepared work"
        for folder, extension in (("res", "bin"), ("asm", "dxbc.asm")):
            (self.work / folder).mkdir(parents=True)
            for shader in range(401, 433):
                (self.work / folder / f"RCDATA_{shader}.{extension}").write_bytes(b"synthetic")

        self.dll = self.root / "licensed copy" / "Lossless.dll"
        self.dll.parent.mkdir()
        self.dll.write_bytes(b"synthetic DLL")
        self.output = self.root / "local output"
        self.enterContext(patch.object(builder, "KIT_SHA256", builder.digest(self.archive)))
        self.enterContext(patch.object(builder, "DLL_SHA256", builder.digest(self.dll)))
        profiles = {flow: (sha256(f"synthetic flow {flow}\n".encode()).hexdigest(), "")
                    for flow in (25, 33, 50)}
        self.enterContext(patch.object(builder, "PROFILES", profiles))

    def test_auto_profile_publishes_only_verified_tiers(self):
        template = b"synthetic 4K graph"
        resized = {height: f"synthetic graph {height}" for height in (1440, 1080)}
        references = {2160: builder.PROFILES[33][0],
                      **{height: sha256(data.encode()).hexdigest()
                         for height, data in resized.items()}}
        profiles = {33: (references[2160], sha256(template).hexdigest())}

        def complete_command(command, cwd, **options):
            if command[0] == "bash":
                (cwd / "data").mkdir()
                (cwd / "data/pack_3840x2160_f33.txt").write_bytes(template)
                (cwd / builder.PACK_NAME).write_bytes(b"synthetic flow 33\n")
            else:
                self.assertEqual(command[2], cwd / "tools/ngpack.py")
                self.assertEqual(command[4], cwd / "work/ngs")
                command[5].write_bytes(command[3].read_bytes())

        options = ("--prepared", str(self.work), "--profile", "auto")
        with patch.dict(builder.PROFILES, profiles), patch.object(builder, "AUTO_PACKS", references):
            with patch.object(builder.subprocess, "run", side_effect=complete_command):
                with patch.object(builder, "resize_manifest", side_effect=lambda source, w, h: resized[h]):
                    with patch.dict(references, {1080: "0" * 64}):
                        code, message = self.run_builder(*options)
                        self.assertEqual(code, 1)
                        self.assertIn("1920x1080 reference", message)
                        self.assertFalse(self.output.exists())
                    self.assertEqual(self.run_builder(*options), (0, ""))
        report = json.loads((self.output / "build.json").read_bytes())
        self.assertEqual((report["flow"], report["profile"]), (33, "auto"))
        self.assertEqual([entry["height"] for entry in report["packs"]], list(references))
        expected_files = {"build.json"}
        for entry in report["packs"]:
            height = entry["height"]
            pack = self.output / f"graph{height}.ngp"
            expected_files.add(pack.name)
            self.assertEqual(entry, dict(width=height * 16 // 9, height=height, pack=pack.name,
                                         pack_sha256=builder.digest(pack),
                                         pack_bytes=pack.stat().st_size))
        self.assertEqual({path.name for path in self.output.iterdir()}, expected_files)

    def test_auto_profile_rejects_incompatible_options(self):
        options = ("--prepared", str(self.work), "--profile", "auto")
        for extra in (("--flow", "50"), ("--experimental-hdr",)):
            code, message = self.run_builder(*options, *extra)
            self.assertEqual(code, 1)
            self.assertIn("requires Flow 33 SDR", message)
        self.assertFalse(self.output.exists())

    def run_builder(self, *options):
        with redirect_stdout(StringIO()), redirect_stderr(StringIO()) as stderr:
            arguments = ["--kit", str(self.archive), "--output", str(self.output), *options]
            try:
                builder.main(arguments)
            except SystemExit as error:
                return error.code, stderr.getvalue()
        return 0, ""

    def test_prepared_default_and_reproducible_report(self):
        before = builder.digest(self.archive)
        self.assertEqual(self.run_builder("--prepared", str(self.work)), (0, ""))
        first_report = (self.output / "build.json").read_bytes()
        self.assertEqual(json.loads(first_report), {
            "format": "NGP1", "width": 3840, "height": 2160, "flow": 33,
            "kit_sha256": before, "input": "prepared", "pack_bytes": 18,
            "pack_sha256": builder.digest(self.output / "lsfg4.ngp"),
        })
        self.assertEqual(set(path.name for path in self.output.iterdir()), {"lsfg4.ngp", "build.json"})
        self.output = self.root / "second output"
        self.assertEqual(self.run_builder("--prepared", str(self.work)), (0, ""))
        self.assertEqual((self.output / "build.json").read_bytes(), first_report)
        self.assertEqual(builder.digest(self.archive), before)
        self.assertEqual(set(path.name for path in self.work.iterdir()), {"res", "asm"})

    def test_dll_input_and_explicit_profiles(self):
        for flow in (25, 50):
            with self.subTest(flow=flow):
                self.output = self.root / f"flow {flow}"
                self.assertEqual(self.run_builder("--dll", str(self.dll), "--flow", str(flow)), (0, ""))
                report = json.loads((self.output / "build.json").read_bytes())
                self.assertEqual(report["flow"], flow)
                self.assertEqual(report["input"], "dll")
                self.assertEqual(report["dll_sha256"], builder.digest(self.dll))

    def test_refuses_existing_output(self):
        self.output.mkdir()
        marker = self.output / "lsfg4.ngp"
        marker.write_bytes(b"existing pack")
        code, message = self.run_builder("--prepared", str(self.work))
        self.assertEqual(code, 1)
        self.assertIn("Output already exists", message)
        self.assertEqual(marker.read_bytes(), b"existing pack")

    def test_hdr_changes_only_full_resolution_color_and_h(self):
        data = self.root / "data"
        data.mkdir()
        graph = data / "pack_3840x2160_f33.txt"
        block = bytes(16) + bytes(range(16))
        roles = ("newer", "older", "scratch", "added", "work")
        graph.write_text(f"block {block.hex()} phase 20\n" + "".join(
            f"image {role.upper()} rgba8 3840 2160 {role}\n" for role in roles))
        shaders = data / "shaders.txt"
        shaders.write_text("401 401 u0=rgba8,u1=rgba8\n402 402 u0=rgba8\n404 404 u0=rgba8\n")
        with patch.dict(builder.PROFILES, {33: ("", builder.digest(graph))}):
            builder.prepare_hdr_experiment(self.root, 33)
        rows = graph.read_text().splitlines()
        self.assertEqual(bytes.fromhex(rows[0].split()[1]), bytes(12) + b"\x01" + block[13:])
        self.assertEqual([row.split()[2] for row in rows[1:]], ["rgba16f"] * 4 + ["rgba8"])
        self.assertEqual(shaders.read_text(),
                         "401 401 u0=rgba16f,u1=rgba8\n402 402 u0=rgba8\n404 404 u0=rgba16f\n")
        with self.assertRaisesRegex(ValueError, "Unexpected 4K"):
            builder.prepare_hdr_experiment(self.root, 33)

    def test_hdr_publication_requires_matching_modules(self):
        def compile_fixture(kit, flow):
            spv = kit / "work/spv"
            spv.mkdir(parents=True)
            for ident in range(401, 433):
                (spv / f"{ident}.spv").write_bytes(bytes([ident - 401]))

        self.enterContext(patch.object(builder, "prepare_hdr_experiment", compile_fixture))
        self.enterContext(patch.dict(builder.FP16_PACKS, {33: builder.PROFILES[33][0]}))
        args = ("--prepared", str(self.work), "--experimental-hdr")
        code, message = self.run_builder(*args)
        self.assertEqual(code, 1)
        self.assertIn("SPIR-V inventory", message)
        self.assertFalse(self.output.exists())
        with patch.object(builder, "FP16_MODULES", sha256(bytes(range(32))).hexdigest()):
            self.assertEqual(self.run_builder(*args), (0, ""))
        self.assertEqual({p.name for p in self.output.iterdir()},
                         {"lsfg4-fp16.ngp", "401.spv", "404.spv", "build.json"})
        report = json.loads((self.output / "build.json").read_bytes())
        self.assertEqual((report["color_format"], report["h"]), ("rgba16f", 1))
        self.assertEqual(report["pack_sha256"], builder.digest(self.output / "lsfg4-fp16.ngp"))

    def test_refuses_unverified_inputs_and_packs(self):
        with patch.object(builder, "KIT_SHA256", "0" * 64):
            code, message = self.run_builder("--prepared", str(self.work))
            self.assertEqual(code, 1)
            self.assertIn("verified FGNG", message)
        with patch.object(builder, "DLL_SHA256", "0" * 64):
            code, message = self.run_builder("--dll", str(self.dll))
            self.assertEqual(code, 1)
            self.assertIn("supported Lossless.dll", message)
        with patch.dict(builder.PROFILES, {33: ("0" * 64, "")}):
            code, message = self.run_builder("--prepared", str(self.work))
            self.assertEqual(code, 1)
            self.assertIn("Flow 33 reference", message)
        self.assertFalse(self.output.exists())
        self.assertFalse(list(self.root.glob("lsfg4-*")))

    def test_requires_one_input_and_supported_flow(self):
        self.assertEqual(self.run_builder()[0], 2)
        self.assertEqual(self.run_builder("--dll", str(self.dll), "--prepared", str(self.work))[0], 2)
        self.assertEqual(self.run_builder("--prepared", str(self.work), "--flow", "32")[0], 2)
        self.assertFalse(self.output.exists())

    def test_failed_build_publishes_nothing(self):
        with patch.object(builder.subprocess, "run", side_effect=subprocess.CalledProcessError(3, "kit")):
            code, message = self.run_builder("--prepared", str(self.work))
        self.assertEqual(code, 1)
        self.assertIn("exit status 3", message)
        self.assertFalse(self.output.exists())
        self.assertFalse(list(self.root.glob("lsfg4-*")))


if __name__ == "__main__":
    unittest.main()
