"""Synthetic comparison logs only."""
import unittest
from analyze75 import compare, crops
from test_analyze73 import fixture


def comparison():
    windows = []
    for i, flow in enumerate((33,50,33,50)):
        marker = f"build=75 window={i} flow={flow}"
        windows.append(fixture().replace("build=73",marker).replace("73 COMPLETE",""))
        if i<2:
            for speed in (12,36):
                for pair in range(1,17):
                    windows.append(f"75 flow={flow} speed={speed} pair={pair} "
                                   "abs=388800 sq=388800 hud=7056 motion=89760 large=0\n")
    return "".join(windows)+"73 COMPLETE\n"


class TestComparison(unittest.TestCase):
    def test_quality(self):
        result = compare(comparison())
        self.assertEqual(result["flow50"]["gpu_ns"]["samples"],240)
        self.assertTrue(result["flow50"]["under_4ms"])
        for flow in ("flow33","flow50"):
            for speed in (12,36):
                q = result[flow]["quality"][speed]
                self.assertEqual(q["rgb_mae"],1)
                self.assertEqual(q["hud_region_mae"],1)
                self.assertEqual(q["motion_region_mae"],1)
                self.assertAlmostEqual(q["psnr_db"],48.1308,places=4)

    def test_invalid(self):
        for key in ("window=2","flow=50","speed=36","pair=119","73 COMPLETE"):
            with self.assertRaises(ValueError):
                compare(comparison().replace(key,"missing",1))

    def test_crops(self):
        log = "".join(f"75 crop={f} row={y} part={x} " + "345678"*32+"\n"
                      for f in (0,33,50) for y in range(64) for x in range(3))
        self.assertEqual(crops(log)[50],bytes.fromhex("345678")*96*64)
        with self.assertRaises(ValueError):
            crops(log[:-3])


if __name__ == "__main__":
    unittest.main()
