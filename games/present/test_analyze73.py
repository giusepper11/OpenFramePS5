"""Synthetic logs only."""
import unittest
from analyze73 import analyze


def fixture():
    return ("build=73 synthetic\n73 fixed=2 work=20 commands=2 display=30 peak=54\n" +
            "".join(f"73 pair={i} seed={100 if i==0 else 0} real=30 added=70 gpu=100 "
                    "dt=16666,16667 edge=100 hud=255 dark=4\n" for i in range(120)) +
            "73 generated=120 displayed_mid=120 real=121 fallback_clock=0 bypass=1 "
            "allocations=3 new=0\n73 COMPLETE\n")


class TestWindow(unittest.TestCase):
    def test_complete(self):
        result = analyze(fixture())
        self.assertEqual(result["confirmed_fps"], 60.001)
        self.assertEqual(result["source_fps"], 30.0)
        self.assertEqual(result["generation_ns"]["samples"], 120)
        self.assertTrue(result["under_4ms"])
        self.assertEqual(result["hud_abs_error"]["maximum"], 0)

    def test_missing_timing(self):
        report = analyze(fixture().replace("real=30 added=70 gpu=100", "real=0 added=0 gpu=0"))
        self.assertFalse(report["under_4ms"])
        self.assertIsNone(report["generation_ns"])

    def test_invalid(self):
        for key in ("pair=70", "peak=54", "added=70", "displayed_mid=120", "73 COMPLETE"):
            with self.assertRaises(ValueError):
                analyze(fixture().replace(key, "missing", 1))


if __name__ == "__main__":
    unittest.main()
