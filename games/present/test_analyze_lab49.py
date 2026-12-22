"""Synthetic telemetry for the Hangar AGC load sweep."""
import unittest

from analyze_lab49 import PAIRS, PLAN, STAGES, analyze


def fixture(resized=False):
    yield f"build={50 if resized else 49} HANGAR RT LSFG 4.0 Vulkan+AGC3 load"
    yield "variant tiled=0 barriers=1"
    yield "surface=14 route=14 distinct_devices=1"
    yield "route=14 input=import import_error_line=0"
    yield "opening buffers=3 stride=10485760"
    yield "memory hangar=500 peak=800 graph=220 probe=16 shared=20971520 output=31457280"
    flips = 0
    for phase, (target, mode, flow) in enumerate(PLAN):
        if resized:
            flow = 33
            h = (2160, 1440, 1080)[phase % 3]
            yield f"extent phase={phase} width={h*16//9} height={h}"
        generated = PAIRS if mode else 0
        graph = 200 if flow == 33 else 180
        duration = 4000000 if not mode else 6000000
        mid_sig = f"{flow:08x}" if generated else "00000000"
        flips += PAIRS + generated + 1
        yield f"begin phase={phase} mode={mode} pairs={PAIRS} repeat=0"
        yield f"profile phase={phase} flow={flow} bytes={graph}"
        yield f"latency phase={phase} lighting=3 delay=0 real50=35000 real95=42000 real99=45000 first95=42000"
        yield (f"result phase={phase} mode={mode} real={PAIRS} mid={generated} hold=0 us={duration} "
               "late=2 dt95=33366 dt99=35000 max=50000 fallback=0")
        yield (f"work phase={phase} render50={target-200} render95={target+1200} "
               f"over=3 mid95={6500 if generated else 0} age95=35000 blocked=0 "
               f"changed={PAIRS} distinct={generated} real_sig=abcd1234 mid_sig={mid_sig}")
        yield f"resident phase={phase} hangar=500 graph={graph}"
        costs = (3, 190, 12, 5, 10, 5020, 4, 170, 7000) if generated else (0,) * len(STAGES)
        fields = " ".join(f"{k}={v}" for k, v in zip(STAGES, costs, strict=True))
        for pct in (50, 95):
            yield f"stages phase={phase} pct={pct} n={generated} {fields}"
        ticks = 500000 if generated else 0
        yield (f"gpu phase={phase} valid={generated} ticks50={ticks} ticks95={ticks} "
               f"ticks_sum={ticks*generated} submit_us={5030*generated} dispatches={301*generated} "
               f"barriers={247*generated} flushes={247*generated} words={19141*generated}")
        yield f"load phase={phase} target={target} rounds={0 if phase==14 else 200} real_late={2 if not mode else 5}"
    a, b = divmod(flips, 3)
    yield f"handoff buffers=3 slots={a+bool(b)}/{a+(b==2)}/{a}/0 retired={flips-1} blank=confirmed"
    yield "COMPLETE requesting shell exit"


class LoadSweepTests(unittest.TestCase):
    def setUp(self):
        self.log = "\n".join(f"[PresentLab] {line}" for line in fixture())

    def test_load_sweep(self):
        mem, rows = analyze(self.log.splitlines())
        self.assertEqual(mem["graph"], 220)
        self.assertEqual(len(rows), 15)
        self.assertEqual(rows[0]["mode"], "direct")
        self.assertEqual(rows[0]["real_fps"], "30.000")
        self.assertEqual(rows[0]["generated_fps"], "0.000")
        self.assertEqual(rows[0]["gpu95_us"], "0.00")
        self.assertEqual(rows[1]["mode"], "paced")
        self.assertEqual(rows[1]["output_fps"], "40.000")
        self.assertEqual(rows[1]["generated_fps"], "20.000")
        self.assertEqual(rows[1]["gpu95_us"], "5000.00")
        self.assertEqual(rows[1]["residual_mean_us"], "30.00")
        self.assertEqual(rows[-1]["render50_us"], 31800)
        self.assertEqual(rows[-1]["load_rounds_last"], 0)

    def test_invalid_capture(self):
        for old, new in (
            ("target=20000", "target=19999"), ("variant tiled=0", "variant tiled=1"),
            ("mode=0 pairs=120", "mode=2 pairs=120"), ("flow=33", "flow=25"),
            ("n=0 prep=0", "n=0 prep=1"), ("valid=0 ticks50=0", "valid=0 ticks50=1"),
            ("valid=120", "valid=119"), ("rounds=200", "rounds=24577"),
            ("rounds=200 real_late=2", "rounds=200 real_late=0"),
            ("blank=confirmed", "blank=unconfirmed"), ("mid_sig=00000021", "mid_sig=00000022"),
            ("real_sig=abcd1234", "real_sig=abdd1234"), ("COMPLETE", "FAIL"),
        ):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(self.log.replace(old, new, 1).splitlines())
        with self.assertRaises(ValueError):
            analyze((self.log + "\n" + self.log).splitlines())

    def test_resized(self):
        lines = ["[PresentLab] " + line for line in fixture(True)]
        _, rows = analyze(lines)
        self.assertEqual([r["graph_height"] for r in rows], [2160,1440,1080]*5)
        with self.assertRaises(ValueError):
            analyze([line.replace("height=1440", "height=1080") for line in lines])

    def test_custom_cap(self):
        log = self.log.replace("rounds=200", "rounds=4096")
        _, rows = analyze(log.splitlines(), max_rounds=4096)
        self.assertEqual(rows[0]["load_capped_last"], 1)
        self.assertEqual(rows[-1]["load_capped_last"], 0)
        with self.assertRaises(ValueError):
            analyze(log.splitlines(), max_rounds=4095)


if __name__ == "__main__":
    unittest.main()
