import unittest
from fgng_check import inspect


class Check(unittest.TestCase):
    def setUp(self):
        self.line = ("build=13 app=24 title=PPSA01547 profile=selected source=dce "
                     "probe=sampling error=0 fg_active=0 provider=none family=rage "
                     "reason=no-final-surface w=1,1,500002,15,500500,0,0,121 "
                     "w=2,500003,1000005,15,500500,0,0,121")
        self.run_data = dict(title_id="PPSA01547", version="01.003.001",
                             firmware="13.60", samples=[self.line, self.line])

    def test_evidence(self):
        r = inspect(self.run_data)
        self.assertEqual((r["valid"], r["median_display_fps"]), (2, 29.97))
        self.assertFalse(r["live_lsfg_verified"])
        self.run_data["samples"] = [self.line.replace("15,500500", "30,500500")]
        self.assertEqual(r["windows_60hz"], 0)
        high = inspect(self.run_data)
        self.assertEqual(high["windows_60hz"], 2)
        self.assertEqual(high["level"], "L0")
        self.assertFalse(high["live_lsfg_verified"])

    def test_mismatch(self):
        for a,b in [("app=24","app=25"), ("01547","38500"), ("active=0","active=1"),
                    ("w=1,1,", "w=1,3,")]:
            self.run_data["samples"] = [self.line, self.line.replace(a,b)]
            with self.assertRaises(ValueError):
                inspect(self.run_data)
        self.run_data.update(version="01.002.001", samples=[self.line])
        with self.assertRaises(ValueError):
            inspect(self.run_data)


if __name__ == "__main__":
    unittest.main()
