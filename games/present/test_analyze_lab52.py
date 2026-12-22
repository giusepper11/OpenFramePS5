"""Synthetic log fixtures for the continuous adapter's capture analyzer."""
import unittest

from analyze_lab49 import STAGES
from analyze_lab52 import PLANS, analyze
from compare_lab62 import summarize


def synthetic_capture(plan="ramp", build=52, solo=False):
    labs = (54,) if build == 54 and solo else {52: (52,53), 54: (53,54)}.get(build, (build,))
    native = build >= 56
    yield {52: "build=52 HANGAR RT LSFG 4.0 Vulkan+AGC3 continuous",
           54: "build=54 HANGAR RT LSFG 4.0 Vulkan+AGC3 " + ("solo" if solo else "recovery")}.get(
               build, f"build={build} HANGAR RT LSFG 4.0 native AGC presenter")
    yield "variant tiled=0 barriers=1"
    yield "surface=56 route=14 presenter=AGC" if native else "surface=14 route=14 distinct_devices=1"
    yield "route=14 input=shared import_error_line=0" if native else "route=14 input=import import_error_line=0"
    yield "opening buffers=3 stride=10485760"
    if native:
        for height in (1080,1440,2160):
            yield f"conversion lab=55 height={height} pass=1"
    yield "memory hangar=500 peak=501 graph=2048 probe=512 shared=20971520 output=31457280"
    windows = len(PLANS[plan])
    pairs = windows * 60
    generated = pairs - 60
    for phase, lab in enumerate(labs):
        yield f"begin phase={phase} mode=2 pairs={pairs} repeat=0"
        yield f"profile phase={phase} flow=33 bytes=1024"
        for window, target in enumerate(PLANS[plan]):
            start, end, uhd, direct = (
                (2160, 0, 60, 0) if window == 0 else
                (0, 2160, 0, 60) if window == 1 else
                (2160, 2160, 60, 0)
            )
            yield (f"stream lab={lab} window={window} target={target * 1000} start={start} end={end} "
                   f"uhd={uhd} qhd=0 hd=0 direct={direct} us=2000000 late=0 first=30000 max=35000 "
                   f"render95=18000 mid95={10000 if uhd else 0}")
            if start != end:
                yield f"change lab={lab} pair={(window + 1) * 60} from={start} to={end} setup=200"
        yield f"latency phase={phase} lighting=3 delay=0 real50=18000 real95=32000 real99=38000 first95=30000"
        yield (f"result phase={phase} mode=2 real={pairs} mid={generated} hold=0 us={2000000 * windows} "
               "late=0 dt95=16000 dt99=18000 max=33000 fallback=0")
        yield (f"work phase={phase} render50=15000 render95=18000 over=0 mid95=10000 age95=14000 "
               f"blocked=0 changed={pairs-20} distinct={generated-12} real_sig=12ab3456 mid_sig=123cd789")
        yield f"resident phase={phase} hangar=500 graph=1024"
        for pct in (50, 95):
            stage_values = " ".join(f"{name}=100" for name in STAGES)
            yield f"stages phase={phase} pct={pct} n={generated} {stage_values}"
        dispatches = 301 * generated
        yield (f"gpu phase={phase} valid={generated} ticks50=100 ticks95=110 ticks_sum=100000 "
               f"submit_us=2000 dispatches={dispatches} barriers=1000 flushes=1000 words={dispatches * 5}")
    flips = len(labs) * (pairs + generated + 1)
    base, remainder = divmod(flips, 3)
    yield (f"handoff buffers=3 slots={base + (remainder > 0)}/{base + (remainder > 1)}/{base}/0 "
           f"retired={flips-1} blank=confirmed")
    yield "COMPLETE requesting shell exit"


def parse(messages, plan="ramp"):
    return analyze((f"[PresentLab] {line}" for line in messages), plan)


class AnalyzeLab52Tests(unittest.TestCase):
    def test_recovery_and_native(self):
        self.assertEqual({r["lab"] for r in parse(synthetic_capture(build=54))}, {53,54})
        for build in (56, 57, 58, 59, 61):
            with self.subTest(build=build):
                lines = list(synthetic_capture(build=build))
                self.assertEqual({r["lab"] for r in parse(lines)}, {build})
                with self.assertRaises(ValueError):
                    parse(line.replace("height=1440 pass=1", "height=1440 pass=0") for line in lines)

    def test_lab59_soak(self):
        rows = parse(synthetic_capture("soak", build=59), "soak")
        self.assertEqual(list(range(48)), [r["window"] for r in rows])
        self.assertEqual([target * 1000 for target in PLANS["burst"]] * 3,
                         [r["target_us"] for r in rows])
        with self.assertRaisesRegex(ValueError, "soak requires standalone"):
            parse(synthetic_capture("soak", build=54), "soak")
        with self.assertRaisesRegex(ValueError, "invalid phase 0 plan"):
            parse(synthetic_capture("burst", build=59), "soak")

    def test_lab62_cycle_comparison(self):
        for lab in (54, 57, 58, 61):
            with self.subTest(lab=lab):
                lines = list(synthetic_capture("soak", lab, solo=(lab == 54)))
                lines = [line.replace("late=0 first=30000 max=35000", "late=3 first=30000 max=45000")
                         if f"stream lab={lab} window=16 " in line else line for line in lines]
                cycles = list(summarize((f"[PresentLab] {line}" for line in lines), "soak", lab))
                self.assertEqual([1, 2, 3], [cycle["cycle"] for cycle in cycles])
                self.assertEqual([0, 3, 0], [cycle["real_late"] for cycle in cycles])
                self.assertEqual([35000, 45000, 35000], [cycle["max_real_interval_us"] for cycle in cycles])
                self.assertEqual([900, 960, 960], [cycle["generated"] for cycle in cycles])
                self.assertEqual(["30.000"] * 3, [cycle["real_fps"] for cycle in cycles])
                self.assertEqual(["58.125", "60.000", "60.000"], [cycle["output_fps"] for cycle in cycles])
                self.assertEqual([10000] * 3, [cycle["phase_mid95_us"] for cycle in cycles])
                self.assertEqual([30000] * 3, [cycle["phase_first_latency95_us"] for cycle in cycles])
                with self.assertRaisesRegex(ValueError, "expected standalone Lab59"):
                    list(summarize((f"[PresentLab] {line}" for line in lines), "soak", 59))
        normal = (f"[PresentLab] {line}" for line in synthetic_capture("normal", 61))
        self.assertEqual([1], [row["cycle"] for row in summarize(normal, "normal", 61)])

    def test_paired_window_cadence(self):
        for plan in ("normal", "ramp", "burst"):
            with self.subTest(plan=plan):
                rows = parse(synthetic_capture(plan), plan)
                self.assertEqual(2 * len(PLANS[plan]), len(rows))
                self.assertEqual(60, rows[0]["reaction_pair_offset"])
                self.assertEqual("30.000", rows[0]["real_fps"])
                self.assertEqual("60.000", rows[0]["output_fps"])
                self.assertEqual("30.000", rows[1]["output_fps"])
                self.assertEqual(53, rows[len(PLANS[plan])]["lab"])

    def test_inconsistent_telemetry(self):
        for old, new, error in (
            ("lab=53 pair=60", "lab=53 pair=59", "graph usage"),
            ("lab=52 pair=60", "lab=52 pair=61", "invalid change"),
            ("target=20000 start=0", "target=24000 start=0", "stream plan"),
            ("us=44000000", "us=44000001", "totals"),
            ("stages phase=0 pct=50 n=1260", "stages phase=0 pct=50 n=1259", "stage samples"),
            ("retired=5161", "retired=5160", "handoff"),
        ):
            with self.subTest(old=old):
                lines = list(synthetic_capture())
                self.assertTrue(any(old in line for line in lines))
                with self.assertRaisesRegex(ValueError, error):
                    parse(line.replace(old, new, 1) for line in lines)


if __name__ == "__main__":
    unittest.main()
