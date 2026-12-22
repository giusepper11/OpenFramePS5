"""Synthetic graph resolution captures and the paired Lab 48 quality control."""
import re
import unittest

from analyze_lab50 import compare
from test_compare_lab48 import quality_fixture


GEOMETRY = ((3840, 2160, 166), (2560, 1440, 80), (1920, 1080, 40))


def graph_quality(control):
    for line in control.splitlines():
        line = line.replace("build=15", "build=50")
        match = re.search(r"phase=(\d+) ", line)
        if match:
            phase = int(match[1])
            width, height, size = GEOMETRY[phase//2]
            if "begin " in line:
                yield f"[PresentLab] extent phase={phase} width={width} height={height}"
            line = re.sub(r"flow=\d+ bytes=\d+", f"flow=33 bytes={size}", line)
            line = re.sub(r"graph=\d+", f"graph={size}", line)
            line = line.replace("dispatches=39960 barriers=32640 flushes=32640",
                                "dispatches=36120 barriers=29640 flushes=29640")
            if height != 2160:
                line = line.replace("mid_sig=123456ab", "mid_sig=03214567")
        yield line


def graph_timing():
    yield "build=50 HANGAR RT LSFG 4.0 Vulkan+AGC3 timing"
    yield "variant tiled=0 barriers=1"
    yield "surface=14 route=14 distinct_devices=1"
    yield "route=14 input=import import_error_line=0"
    yield "opening buffers=3 stride=10485760"
    yield "memory hangar=500 peak=800 graph=200 probe=16 shared=20971520 output=31457280"
    flips = 0
    for index, (width, height, size) in enumerate(GEOMETRY):
        for offset, pairs in enumerate((60, 240)):
            phase = 2 * index + offset
            flips += 2 * pairs + 1
            yield f"extent phase={phase} width={width} height={height}"
            yield f"begin phase={phase} mode=2 pairs={pairs} repeat=0"
            yield f"profile phase={phase} flow=33 bytes={size}"
            yield f"latency phase={phase} lighting=3 delay=7500 real50=28000 real95=35000 real99=36000 first95=28000"
            yield (f"result phase={phase} mode=2 real={pairs} mid={pairs} hold=0 us={pairs*33366} "
                   "late=0 dt95=16683 dt99=16683 max=16683 fallback=0")
            yield (f"work phase={phase} render50=15000 render95=17000 over=0 "
                   f"mid95=6800 age95=23000 blocked=0 changed={pairs} distinct={pairs} "
                   f"real_sig=12345678 mid_sig={height:08x}")
            yield f"resident phase={phase} hangar=500 graph={size}"
            for pct in (50, 95):
                yield (f"stages phase={phase} pct={pct} n={pairs} prep=2 input=200 record=14 "
                       "cache=5 send=9 wait=6000 finish=4 output=180 flip=4500")
            yield (f"gpu phase={phase} valid={pairs} ticks50=590000 ticks95=590000 ticks_sum={590000*pairs} "
                   f"submit_us={6009*pairs} dispatches={301*pairs} barriers={247*pairs} "
                   f"flushes={247*pairs} words={19141*pairs}")
    a, b = divmod(flips, 3)
    yield f"handoff buffers=3 slots={a+bool(b)}/{a+(b==2)}/{a}/0 retired={flips-1} blank=confirmed"
    yield "COMPLETE requesting shell exit"


class GraphComparisonTests(unittest.TestCase):
    def setUp(self):
        self.agc48 = quality_fixture(agc=True).splitlines()
        self.quality = "\n".join(graph_quality("\n".join(self.agc48)))
        self.timing = "\n".join(f"[PresentLab] {line}" for line in graph_timing())

    def test_join(self):
        rows = compare(self.timing.splitlines(), self.quality.splitlines(), self.agc48)
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["graph_height"], 2160)
        self.assertEqual(rows[0]["quality_mae"], "1.0000")
        self.assertEqual(rows[0]["agc48_mid_sig_match"], 1)
        self.assertEqual(rows[2]["agc48_mid_sig_match"], 0)
        self.assertEqual(rows[2]["graph_width"], 2560)
        self.assertEqual(rows[3]["step"], 8)
        self.assertEqual(rows[4]["graph_height"], 1080)
        self.assertEqual(rows[4]["timing_pairs"], 240)
        self.assertEqual(rows[4]["timing_gpu95_us"], "5900.00")

    def test_native_quality_requires_conversion_and_matched_references(self):
        from compare_lab55 import compare as compare_native
        native = (self.quality.replace("build=50", "build=55")
                  .replace("Vulkan+AGC3 quality", "native AGC quality")
                  .replace("surface=15 route=15 distinct_devices=1", "surface=55 route=15 presenter=AGC")
                  .replace("input=import", "input=shared")
                  .replace("[PresentLab] memory", "".join(
                      f"[PresentLab] conversion lab=55 height={h} pass=1\n" for h in (1080,1440,2160)
                  ) + "[PresentLab] memory"))
        rows = compare_native(self.quality.splitlines(), native.splitlines())
        self.assertEqual(len(rows), 6)
        self.assertTrue(all(r["delta_mae"] == 0 for r in rows))
        for old, new in (("pass=1", "pass=0"), ("ref_sig=a1234567", "ref_sig=b1234567")):
            with self.assertRaises(ValueError):
                compare_native(self.quality.splitlines(), native.replace(old, new, 1).splitlines())

    def test_rejects_wrong_extent_order_and_missing_phases(self):
        for timing in (self.timing.replace("width=3840", "width=2560", 1), self.timing.rsplit("\n", 1)[0], self.quality):
            with self.assertRaises(ValueError):
                compare(timing.splitlines(), self.quality.splitlines(), self.agc48)

    def test_rejects_reference_or_4k_signature_mismatch(self):
        for old, new, error in (("mid_sig=123456ab", "mid_sig=a1234567", "4K midpoint"),
                                ("real_sig=abcd1234", "real_sig=e1234567", "source grid"),
                                ("ref_sig=a1234567", "ref_sig=b1234567", "reference mismatch")):
            with self.subTest(field=old), self.assertRaisesRegex(ValueError, error):
                compare(self.timing.splitlines(), self.quality.replace(old, new, 1).splitlines(), self.agc48)


if __name__ == "__main__":
    unittest.main()
