import itertools
import unittest
from analyze_viewer import analyze


def fixture(ngp=False):
    if ngp:
        yield "[PresentLab] build=5 HANGAR RT LSFG 4.0 NGP1 3840x2160 flow=50 X2 SDR"
    else:
        yield "[PresentLab] build=4 SPONZA final BGRA8 DIRECT BUFFERED PACED 1920x1080 SDR"
    for n, scene, mode in itertools.product((2, 3, 4), (0, 1), (0, 1, 2)):
        tag = f"[PresentLab] n={n} scene={scene} mode={mode}"
        yield tag + " changed=120 last=123456ab"
        if ngp:
            yield tag + f" distinct={120 if mode else 0} mid95={8000 if mode else 0} mid_sig=123456ab"
        yield tag + f" real=120 mid={120 if mode else 0} hold=0 elapsed_us=4004000 dt95=16690 dt99=16695 late=0 compute95=101 submit95=15000 fallback=0"
        yield tag + " source_us=4004000 source_dt95=33400 render95=2000 age50=20000 age95=20100 blocked=0 producer_late=0"
    yield "[PresentLab] COMPLETE requesting shell exit"


class ViewerLog(unittest.TestCase):
    def test_complete(self):
        rows = analyze(fixture())
        self.assertEqual(len(rows), 18)
        self.assertEqual(sum(row["mid"] for row in rows), 1440)

    def test_ngp(self):
        rows = analyze(fixture(True))
        self.assertEqual(sum(row["distinct"] for row in rows), 1440)
        for old, new in (("distinct=120", "distinct=121"), ("mid95=8000", "mid95=0"),
                         ("mid_sig=123456ab", "mid_sig=xx"), ("flow=50", "flow=75")):
            with self.assertRaises(ValueError):
                analyze(line.replace(old, new) for line in fixture(True))

    def test_handoff(self):
        lines = list(fixture(True))
        lines[0] = lines[0].replace("build=5", "build=6")
        for n, slots in enumerate(("603/603/0/0", "402/402/402/0", "302/302/301/301"), 2):
            lines.insert(25*(n-1), f"[PresentLab] handoff buffers={n} slots={slots} retired=1205 blank=confirmed")
        self.assertEqual(len(analyze(lines)), 18)
        self.assertEqual(len(analyze(line.replace("build=6", "build=7") for line in lines)), 18)
        for old, new in (("302/302", "301/303"), ("1205", "1204"), ("confirmed", "pending")):
            with self.assertRaises(ValueError):
                analyze(line.replace(old, new) for line in lines)
        with self.assertRaises(ValueError):
            analyze(lines[:75] + lines[76:])

    def test_missing_or_repeated(self):
        lines = list(fixture())
        for bad in (lines[1:], lines[:-1], lines[:4]+lines[5:], lines+lines):
            with self.assertRaises(ValueError):
                analyze(bad)

    def test_bad_counts_or_frozen(self):
        for old, new in (("changed=120", "changed=0"), ("mid=120", "mid=119"), ("hold=0", "hold=1")):
            with self.assertRaises(ValueError):
                analyze(line.replace(old, new) for line in fixture())


if __name__ == "__main__":
    unittest.main()
