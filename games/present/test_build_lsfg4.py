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
