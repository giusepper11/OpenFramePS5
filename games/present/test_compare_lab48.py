"""Synthetic tests for the matched-reference SDR quality comparison."""
import unittest

from analyze_lab9 import analyze
from compare_lab48 import compare
from test_analyze_lab9 import fixture


def quality_fixture(agc=False):
    lines = []
    for line in fixture(15):
        if agc:
            line = line.replace("dual Vulkan", "Vulkan+AGC3")
        lines.append("[PresentLab] " + line)
        if not agc:
            continue
        if line.startswith("build="):
            lines.append("[PresentLab] variant tiled=0 barriers=1")
        elif line.startswith("profile "):
            phase, flow, _ = line.split()[1:]
            dispatches = 333 if flow == "flow=50" else 301
            barriers = 272 if flow == "flow=50" else 247
        elif line.startswith("resident "):
            for pct in (50, 95):
                lines.append(f"[PresentLab] stages {phase} pct={pct} n=120 prep=2 input=100 "
                             "record=20 cache=50 send=7 wait=6000 finish=4 output=500 flip=9000")
            lines.append(f"[PresentLab] gpu {phase} valid=120 ticks50=595000 ticks95=595000 "
                         f"ticks_sum=71400000 submit_us=720840 dispatches={dispatches*120} "
                         f"barriers={barriers*120} flushes={barriers*120} words={10000*120}")
    return "\n".join(lines)


class QualityComparisonTests(unittest.TestCase):
    def setUp(self):
        self.vulkan = quality_fixture()
        self.agc = quality_fixture(agc=True)

    def test_labeled_quality(self):
        _, rows = analyze(self.agc.splitlines(), version=15)
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["native_agc"], 3)
        self.assertEqual(rows[0]["gpu95_us"], "5950.00")
        self.assertEqual(rows[0]["scheduled"], 1)
        self.assertEqual(rows[0]["tiled"], 0)
        self.assertEqual(rows[0]["step"], 2)
        self.assertEqual(rows[1]["step"], 8)

    def test_quality_deltas_with_different_outputs(self):
        candidate = self.agc.replace("error=2894400", "error=5788800")
        candidate = candidate.replace("squared=2894400", "squared=11577600")
        candidate = candidate.replace("mid_sig=123456ab", "mid_sig=09112233")
        rows = compare(self.vulkan.splitlines(), candidate.splitlines())
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["mae_delta"], "1.0000")
        self.assertEqual(rows[-1]["agc3_mae"], "2.0000")
        self.assertEqual(rows[-1]["vk_mae"], "1.0000")
        self.assertEqual(rows[-1]["mid_sig_match"], 0)
        self.assertLess(float(rows[-1]["psnr_db_delta"]), 0.0)

    def test_quality_reference_mismatch_is_rejected(self):
        for key, old, new in (
            ("real_sig", "abcd1234", "abcd1235"), ("ref_sig", "a1234567", "a1234568"),
            ("blend", "5788800", "5788801"), ("edges", "100", "101"), ("temporal", "50", "51"),
        ):
            candidate = self.agc.replace(f"{key}={old}", f"{key}={new}")
            with self.subTest(field=key), self.assertRaisesRegex(ValueError, f"reference mismatch in phase 0: {key}"):
                compare(self.vulkan.splitlines(), candidate.splitlines())

    def test_unsupported_inputs_are_rejected(self):
        for candidate in (self.vulkan, self.agc.replace("tiled=0", "tiled=1"),
                          self.agc.replace("barriers=1", "barriers=0"),
                          self.agc.replace("valid=120", "valid=119", 1),
                          self.agc.rsplit("\n", 1)[0]):
            with self.assertRaises(ValueError):
                compare(self.vulkan.splitlines(), candidate.splitlines())
        hdr = "[PresentLab] synthetic linear RGB 0..7.5, FP16 H=1, 4K graph, 1080p SDR output\n" + self.vulkan
        with self.assertRaises(ValueError):
            compare(hdr.splitlines(), self.agc.splitlines())


if __name__ == "__main__":
    unittest.main()
