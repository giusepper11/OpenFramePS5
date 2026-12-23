"""Synthetic paired windows and image comparison failures."""
import unittest

from analyze74 import compare
from test_analyze73 import fixture


def comparison():
    windows = []
    for i in range(4):
        ref = 1-i%2
        body = fixture().replace("build=73", f"build=74 window={i} reference={ref}")
        if not ref:
            body = body.replace("real=30 added=70 gpu=100", "real=20 added=70 gpu=90")
        windows.append(body.replace("73 COMPLETE", ""))
        if i<2:
            for scene,count in enumerate((120,16)):
                windows.append(f"74 reference={ref} scene={scene} pairs={count} mismatches=0\n")
    return "".join(windows)+"73 COMPLETE\n"


class TestComparison(unittest.TestCase):
    def test_pooled(self):
        result = compare(comparison())
        self.assertEqual(result["mean_change_pct"], -10)
        self.assertEqual(result["candidate"]["gpu_ns"]["samples"], 240)
        self.assertEqual(result["candidate"]["flip_us"]["samples"], 480)

    def test_invalid(self):
        for key in ("window=2", "mismatches=0", "pair=119", "73 COMPLETE"):
            with self.assertRaises(ValueError):
                compare(comparison().replace(key, "missing", 1))


if __name__ == "__main__":
    unittest.main()
