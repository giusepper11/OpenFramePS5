"""Synthetic samples for validating the console report parser."""
import unittest

from analyze72 import analyze


def sample():
    signatures = "".join(f"pair={frame} mid={mid} signature=abcd\n"
                         for frame in (0, 119) for mid in (0, 1))
    modes = "stage=real rc=0 resolution=2 dynamic_range=2\nstage=mid rc=0 resolution=2 dynamic_range=2\n"
    reference = "build=69 scene=Sponza \n" + signatures
    log = ("<101> EXEC /app0/eboot.bin\nbuild=72 scene=Sponza \n"
           "fallback_sdr1080=confirmed restored_pq2160=registered\n"
           "stage=restored rc=0 resolution=2 dynamic_range=2\n" + signatures + modes*2 +
           "pairs=120 duration_us=4000000 intervals=239 late=1 fallback=0 "
           "distinct=120 mid_mean_us=7500 mid_max_us=14000\n"
           "window=1 elapsed_ms=4050 bytes=178257920 toggle=1 bypass=1\n"
           "runtime_pairs=120 seeds=1 released=1\nblank=confirmed released=1\n"
           "COMPLETE requesting shell exit\nNOTE_EXIT received : pid=0x65\n")
    return log, reference


class Capture(unittest.TestCase):
    def test_metrics(self):
        info = analyze(*sample(), seconds=4)
        self.assertEqual((info["pairs"], info["fps"], info["midpoint_ms"]), (120, 59.75, 7.5))

    def test_reject(self):
        log, reference = sample()
        with self.assertRaises(ValueError):
            analyze(log, reference)
        for key in ("178257920", "window=1", "0x65", "abcd", "distinct=120", "released=1",
                    "toggle=1", "stage=restored", "scene=Sponza"):
            with self.subTest(key=key), self.assertRaises(ValueError):
                analyze(log.replace(key, "missing", 1), reference, seconds=4)
