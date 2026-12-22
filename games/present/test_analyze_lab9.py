"""Synthetic telemetry for the direct/X2/X3/X4 benchmark parser."""
import unittest
from analyze_lab9 import PLANS, KINDS, analyze


def fixture(version=9, replay=False, visual=False):
    kind = KINDS[version]
    yield f"build={version} HANGAR RT LSFG 4.0 dual Vulkan {kind}"
    yield f"surface={version} route={version} distinct_devices=1"
    yield f"route={version} input=import import_error_line=0"
    yield "opening buffers=3 stride=10485760"
    yield "memory hangar=500 peak=800 graph=200 probe=16 shared=20971520 output=31457280"
    total = 0
    plan = [(2, 60, 0, 0, 0, 0, 0, 33)] * 2 if replay else PLANS[version]
    if visual:
        plan += [(2, 30, 0, 0, 0, 0, 0, 33)] * 2
    for phase, (mode, pairs, repeat, *settings) in enumerate(plan):
        mid = pairs if mode else 0
        yield f"begin phase={phase} mode={mode} pairs={pairs} repeat={repeat}"
        dt = 16683 if mode else 33366
        if version == 25 and phase in (6, 8, 10):
            dt = 33366
        graph = 200
        if version in (14, 15):
            graph = 100 + 2*settings[-1]
            yield f"profile phase={phase} flow={settings[-1]} bytes={graph}"
        if version == 15:
            yield (f"quality phase={phase} step={settings[2]} frames=120 samples=964800 "
                   "error=2894400 blend=5788800 large=0 squared=2894400 ref_sig=a1234567")
            yield f"detail phase={phase} edges=100 gradient=100 loss=2 moving=80 echo=1"
            yield f"reflection phase={phase} reflected=55 reflection=165 temporal=50 variation=10"
        if version in (16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            flow = 25 if version == 25 and 1 <= phase <= 5 else 33
            yield f"profile phase={phase} flow={flow} bytes={graph}"
            if pairs == 5400:
                for source in range(900, 5401, 900):
                    yield (f"sample phase={phase} id={source} entries={source//300} "
                           f"returns={source//300} hangar=500 graph={graph}")
        duration,late=dt*(pairs+mid),0
        if version == 30:
            duration=0
            for window, target in enumerate((30,) if replay else (30, 25, 30, 20, 30, 15, 30)):
                two,three={30:(0,0),25:(24,0),20:(60,0),15:(120,0) if phase else (0,60)}[target]
                size=pairs if replay else 60
                us=size*1001000//target
                late+=two+three
                duration+=us
                yield (f"rate phase={phase} window={window} target={target} duration={us} "
                       f"span={(size-1)*1001000//target} one={size*2-two-three} two={two} three={three} "
                       f"longer=0 spaced={60 if phase and target == 15 else 0} "
                       f"recovery={int(target == 30)} first=14000 endpoint=30000")
        if visual:
            regions = [0] if phase < 2 else [1, 2, 3]
            if phase % 2:
                regions += [4, 5]
            for region in regions:
                samples = pairs * {4: 182, 5: 836}.get(region, 32400)
                yield (f"visual phase={phase} region={region} frames={pairs} samples={samples} "
                       f"error={samples*3} blend={samples*6 if phase>=2 else 0} large=1 blend_large=0")
        if version in (29, 30):
            yield (f"deadline phase={phase} feedback={int(not settings[1])} "
                   "wake95=100 queue05=3500 prime_late=0")
        if version in (13, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            cycles = pairs//300 if settings[2] and repeat == 300 else 0
            mid -= cycles*130
            yield (f"recovery phase={phase} auto={settings[2]} direct={cycles*130} "
                   f"entries={cycles} returns={cycles} enter={62 if cycles else 0} "
                   f"resume={192 if cycles else 0} real_late=1")
        if version in (26, 27):
            mid *= phase % 3 + 1
        total += pairs + mid + 1
        if version in (11, 12, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            delay = settings[1]
            if version in (29, 30) and not delay:
                yield (f"pacer phase={phase} samples={mid-1} low=16000 median=20000 "
                       "high=20000 changes=8")
            else:
                yield (f"pacer phase={phase} samples={(pairs if version in (26, 27) else mid)-1} low={delay or 7000} "
                       f"median={delay or 8000} high={delay or 9000} changes={0 if delay else 12}")
        if version in (12, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            yield f"guard phase={phase} enabled={settings[2]} misses=0 maximum=0 margin=0"
        if version >= 10:
            yield (f"latency phase={phase} lighting={settings[0]} delay={settings[1]} "
                   f"real50=25000 real95=30000 real99=32000 first95={14000 if mode else 30000}")
        yield (f"result phase={phase} mode={mode} real={pairs} mid={mid} hold=0 us={duration if version == 30 else dt*(pairs+mid)} "
               f"late={late} dt95={dt} dt99={dt} max={dt} fallback=0")
        grid = "abcd1235" if replay and phase%2 else "abcd1234"
        if version == 23 and 3 <= phase <= 6:
            grid = "559a76e2" if pairs == 300 else "99b2b76a"
        last = ("123456ab", "abcdef12", "11112222")[phase % 3] if version in (26, 27) else "123456ab"
        yield (f"work phase={phase} render50=9000 render95=10000 over=0 mid95={8000 if mid else 0} "
               f"age95=12000 blocked=0 changed={pairs} distinct={mid} real_sig={grid} mid_sig={last}")
        yield f"resident phase={phase} hangar=500 graph={graph}"
        if 19 <= version <= 25 or version in (29, 30):
            yield f"interpolation phase={phase} completed={mid} seeded={1+cycles}"
        if 20 <= version <= 25 or version in (29, 30):
            yield f"generation phase={phase} confirmed={pairs} midpoints={mid} direct={pairs-mid} ready=1"
        if version == 23:
            lab = 21 if phase < 3 else 22 if phase < 7 else 23
            n = 0 if lab == 21 else pairs + 1
            span = 0 if lab == 21 else (pairs * 1000000 + 29) // 30
            yield (f"capture phase={phase} lab={lab} frames={n} verified={n} "
                   f"ticks={span*30//1000000} span={span}")
        if version in (26, 27):
            first = ("123456ab", "11113333", "11114444")[phase % 3]
            second = ("00000000", last, "123456ab")[phase % 3]
            third = last if phase % 3 == 2 else "00000000"
            yield (f"multi phase={phase} factor={phase%3+2} unique={pairs} first={first} "
                   f"second={second} third={third} p1=7100 p2={800 if phase % 3 else 0} "
                   f"p3={800 if phase % 3 == 2 else 0}")
        if version == 25:
            width = 1920 if phase < 6 else (1280, 1600, 1920)[(phase-6)//2]
            yield (f"display phase={phase} lab={24 if phase < 6 else 25} width={width} "
                   f"height={width*9//16} fps={30 if dt == 33366 else 60} budget=13500 work=18000 next=25")
        if version == 28:
            yield (f"multi phase={phase} factor=2 unique={pairs} first={last} "
                   "second=00000000 third=00000000 p1=8000 p2=0 p3=0")
            yield f"correction phase={phase} filter={phase%4}"
        if version in (27, 28):
            factor = 2 if version == 28 else phase % 3 + 2
            step = 12 if phase < (4 if version == 28 else 3) else 48
            for j in range(1, factor):
                count = (1, 1, 2)[j-1] if factor == 4 else j
                n = 1440 * count
                sig = step * 100 + step * j // factor
                yield (f"fraction phase={phase} step={step} part={j} frames=48 samples=771840 "
                       f"error=800000 blend=900000 moving=1000 echo=4 ref_sig={sig:08x}")
                yield (f"panel phase={phase} part={j} covered={n} cover_error=800 "
                       f"revealed={n} reveal_error=400")
    slots = [(total + 2 - i) // 3 for i in range(3)]
    yield f"handoff buffers=3 slots={slots[0]}/{slots[1]}/{slots[2]}/0 retired={total-1} blank=confirmed"
    yield "COMPLETE requesting shell exit"


class Lab9(unittest.TestCase):
    def test_visual(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(30, replay=True, visual=True))
        log = log.replace("build=30 HANGAR RT", "build=33 CAPTURE").replace(
            "variable X2", "visual X2").replace("hangar=", "renderer=")
        _, rows = analyze(log.splitlines(), version=33)
        ogm = log.replace("build=33", "build=40").replace("visual X2", "OGM X2")
        self.assertEqual(analyze(ogm.splitlines(), version=40)[1], rows)
        with self.assertRaises(ValueError):
            analyze(log.splitlines(), version=40)
        self.assertEqual(len(rows), 12)
        self.assertEqual(rows[0]["blend_mae"], "")
        self.assertEqual((rows[-1]["mae"], rows[-1]["blend_mae"]), ("1.0000", "2.0000"))
        for old, new in (("samples=972000", "samples=971999"), ("region=5", "region=4"),
                         ("blend=0 ", "blend=1 "), ("large=1 ", "large=9999999 "),
                         ("frames=30", "frames=60"), ("one=60 ", "one=120 ")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                self.assertIn(old, log)
                analyze(log.replace(old, new).splitlines(), version=33)

    def test_capture_replay(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(30, replay=True))
        log = log.replace("build=30 HANGAR RT", "build=32 CAPTURE").replace(
            "variable X2", "SDR replay X2").replace("hangar=", "renderer=")
        _, rows = analyze(log.splitlines(), version=32)
        self.assertEqual([r["distinct"] for r in rows], [60, 60])
        for old, new in (("abcd1235", "abcd1234"), ("CAPTURE", "SPONZA"),
                         ("distinct=60", "distinct=59"), ("confirmed=60", "confirmed=59")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new).splitlines(), version=32)

    def test_variable(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(30)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=30)
        with self.assertRaises(ValueError):
            analyze(log.splitlines(), version=31)
        uhd = log.replace("build=30", "build=31").replace("variable X2", "UHD fixture X2")
        self.assertEqual(analyze(uhd.splitlines(), version=31)[1], rows)
        self.assertEqual(len(rows), 14)
        self.assertEqual(rows[5]["three"], 60)
        self.assertEqual(rows[12]["two"], 120)
        for old, new in (("target=25", "target=20"), ("one=96", "one=95"),
                         ("spaced=0", "spaced=1"), ("late=144", "late=143"),
                         ("duration=2002000", "duration=2002001"), ("recovery=1", "recovery=52"),
                         ("span=2362360", "span=1000"), ("seeded=1", "seeded=2")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                self.assertIn(old, log)
                analyze(log.replace(old, new, 1).splitlines(), version=30)

    def test_deadline(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(29)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=29)
        live = log.replace("build=29", "build=41").replace("X2 latency", "live OGM X2")
        self.assertEqual(analyze(live.splitlines(), version=41)[1], rows)
        with self.assertRaises(ValueError):
            analyze(log.splitlines(), version=41)
        self.assertEqual([r["feedback"] for r in rows], [0]*8+[1, 1])
        for old, new in (("feedback=1", "feedback=0"), ("prime_late=0", "prime_late=1"),
                         ("high=20000 changes=8", "high=20500 changes=8"),
                         ("midpoints=90", "midpoints=89"), ("mid_sig=123456ab", "mid_sig=123456aa"),
                         ("queue05=3500", "queue05=50000")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                self.assertIn(old, log)
                analyze(log.replace(old, new, 1).splitlines(), version=29)

    def test_correction(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(28)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=28)
        self.assertEqual([r["filter"] for r in rows], [0, 1, 2, 3]*2)
        for old, new in (("filter=1", "filter=0"), ("factor=2", "factor=3"),
                         ("moving=1000", "moving=999"), ("blend=900000", "blend=899999"),
                         ("ref_sig=000004b6", "ref_sig=deadbeef")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                self.assertIn(old, log)
                analyze(log.replace(old, new, 1).splitlines(), version=28)

    def test_fractions(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(27)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=27)
        self.assertEqual(len(rows), 12)
        for old, new in (("step=48", "step=12"), ("covered=1440", "covered=2880"),
                         ("echo=4", "echo=1001"), ("samples=771840", "samples=0"),
                         ("error=800000", "error=800001"), ("ref_sig=000004b6", "ref_sig=deadbeef")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                self.assertIn(old, log)
                analyze(log.replace(old, new, 1).splitlines(), version=27)

    def test_multi(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(26)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=26)
        self.assertEqual([r["mid"] for r in rows], [120, 240, 360])
        for old, new in (("unique=120", "unique=119"), ("factor=3", "factor=4"),
                         ("second=123456ab", "second=123456ac"), ("p3=800", "p3=0"),
                         ("first=11113333", "first=abcdef12"), ("mid=360", "mid=120")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=26)

    def test_display(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(25)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA")
        _, rows = analyze(log.splitlines(), version=25)
        self.assertEqual(len(rows), 12)
        for old, new in (("width=1280", "width=1920"), ("next=25", "next=33"),
                         ("fps=30", "fps=60"), ("work=18000", "work=8000"),
                         ("flow=25", "flow=50"), ("us=8007840", "us=4003920")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=25)

    def test_capture(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(23)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "MIXED").replace("lighting=3", "lighting=0")
        _, rows = analyze(log.splitlines(), version=23)
        self.assertEqual([r["lab"] for r in rows], [21, 21, 21, 22, 22, 22, 22, 23])
        for old, new in (("lab=23", "lab=22"), ("verified=901", "verified=900"),
                         ("559a76e2", "559a76e3"),
                         ("ticks=900", "ticks=899"), ("span=30000000", "span=0")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=23)

    def test_generation(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(20)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA").replace("lighting=3", "lighting=0")
        _, rows = analyze(log.splitlines(), version=20)
        self.assertEqual(rows[6]["midpoints"], 340)
        for old, new in (("ready=1", "ready=0"), ("confirmed=900", "confirmed=899"),
                         ("midpoints=340", "midpoints=341"), ("direct=260 ready", "direct=259 ready")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=20)

    def test_interpolation(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(19)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA").replace("lighting=3", "lighting=0")
        _, rows = analyze(log.splitlines(), version=19)
        self.assertEqual(rows[6]["seeded"], 3)
        for old, new in (("seeded=3", "seeded=1"), ("completed=340", "completed=339"),
                         ("interpolation phase=5", "interpolation phase=4"), ("route=19", "route=18")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=19)

    def test_pacing(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(18)).replace(
            "hangar=", "renderer=").replace("HANGAR RT", "SPONZA").replace("lighting=3", "lighting=0")
        _, rows = analyze(log.splitlines(), version=18)
        self.assertEqual(rows[6]["returns"], 2)
        for old, new in (("pacing", "portable"), ("route=18", "route=17"), ("resume=192", "resume=191")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=18)

    def test_portable(self):
        hangar = "".join("[PresentLab] " + line + "\n" for line in fixture(17)).replace(
            "hangar=", "renderer=")
        sponza = hangar.replace("HANGAR RT", "SPONZA").replace("lighting=3", "lighting=0")
        for log in (hangar, sponza):
            _, rows = analyze(log.splitlines(), version=17)
            self.assertEqual(len(rows), 8)
            self.assertEqual(rows[6]["returns"], 2)
        for old, new in (("SPONZA", "HANGAR RT"), ("renderer=500", "renderer=501"),
                         ("lighting=0", "lighting=3"), ("flow=33", "flow=25")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(sponza.replace(old, new, 1).splitlines(), version=17)

    def test_integrated(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(16))
        _, rows = analyze(log.splitlines(), version=16)
        self.assertEqual(len(rows), 9)
        self.assertEqual(rows[-1]["samples"], 3059)
        self.assertEqual(rows[-1]["checkpoints"], 6)
        for old, new in (("id=900 ", "id=901 "), ("returns=3 ", "returns=2 "),
                         ("entries=18 returns=18 hangar=500", "entries=18 returns=18 hangar=501"),
                         ("samples=3059", "samples=5399"), ("enabled=1", "enabled=0"),
                         ("direct=2340", "direct=2339"), ("flow=33", "flow=50")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=16)

    def test_quality(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(15))
        _, rows = analyze(log.splitlines(), version=15)
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["mae"], "1.0000")
        self.assertEqual(rows[-1]["echo_pct"], "1.2500")
        for old, new in (("samples=964800", "samples=964799"), ("step=8", "step=2"),
                         ("echo=1", "echo=81"), ("temporal=50", "temporal=0"),
                         ("ref_sig=a1234567", "ref_sig=b1234567"), ("squared=2894400", "squared=1")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=15)

    def test_synthetic_fp16(self):
        marker = "[PresentLab] synthetic linear RGB 0..7.5, FP16 H=1, 4K graph, 1080p SDR output"
        for version in (14, 15):
            log = ["[PresentLab] " + line for line in fixture(version)]
            _, rows = analyze(log, version=version)
            _, tagged = analyze([marker] + log, version=version)
            self.assertEqual(tagged, [dict(row, synthetic_fp16=1) for row in rows])
            with self.assertRaises(ValueError):
                analyze([marker, marker] + log, version=version)

    def test_agc_comparison(self):
        from compare_agc14 import compare
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(14))
        agc = log.replace("dual Vulkan", "Vulkan+AGC")
        rows = compare(log.splitlines(), agc.splitlines())
        self.assertEqual(len(rows), 17)
        self.assertEqual(rows[1]["mid95_delta_us"], 0)
        for bad in (log, agc.replace("abcd1234", "dcba4321"), agc.split("COMPLETE")[0]):
            with self.assertRaises(ValueError):
                compare(log.splitlines(), bad.splitlines())

    def test_agc_v2(self):
        from compare_agc14 import compare
        lines = []
        for line in fixture(14):
            lines.append("[PresentLab] " + line.replace("dual Vulkan", "Vulkan+AGC2"))
            if line.startswith("begin "):
                phase, _, pairs, _ = line.split()[1:]
            if line.startswith("resident "):
                for pct in (50, 95):
                    lines.append(f"[PresentLab] stages {phase} pct={pct} {pairs.replace('pairs=', 'n=')} "
                                 "prep=2 input=100 record=20 cache=50 send=7 wait=6000 finish=4 output=500 flip=9000")
        _, rows = analyze(lines, version=14)
        self.assertEqual(rows[-1]["wait95"], 6000)
        old = ["[PresentLab] " + s.replace("dual Vulkan", "Vulkan+AGC") for s in fixture(14)]
        self.assertIn("agc2_mid95", compare(old, lines)[0])
        for a, b in (("pct=95", "pct=50"), ("n=60 ", "n=59 "), ("wait=6000", "wait=8100")):
            with self.assertRaises(ValueError):
                analyze("\n".join(lines).replace(a,b,1).splitlines(), version=14)

    def test_agc_v3(self):
        from compare_agc14 import compare
        lines = []
        for line in fixture(14):
            lines.append(line.replace("dual Vulkan", "Vulkan+AGC3"))
            if line.startswith("build="):
                lines.append("variant tiled=0 barriers=0")
            elif line.startswith("begin "):
                phase = line.split()[1]
                n = int(line.split()[3].split("=")[1])
            elif line.startswith("profile "):
                count = 333 if "flow=50" in line else 301
            elif line.startswith("resident "):
                for pct in (50, 95):
                    lines.append(f"stages {phase} pct={pct} n={n} prep=2 input=100 record=20 "
                                 "cache=50 send=7 wait=6000 finish=4 output=500 flip=9000")
                lines.append(f"gpu {phase} valid={n} ticks50=595000 ticks95=595000 ticks_sum={595000*n} "
                             f"submit_us={6007*n} dispatches={count*n} barriers={280*n} "
                             f"flushes={280*n} words={10000*n}")
        log = "".join("[PresentLab] "+line+"\n" for line in lines)
        tiled = log.replace("tiled=0", "tiled=1")
        rows = compare(log.splitlines(), tiled.splitlines())
        self.assertEqual(rows[0]["agc3_gpu95_us"], "5950.00")
        self.assertEqual(rows[0]["agc3_residual_mean_us"], "57.00")
        self.assertEqual(rows[0]["mid_match"], 1)
        for a, b in (("valid=60", "valid=59"), ("ticks50=595000", "ticks50=600000"),
                     ("tiled=0", "tiled=2"), ("dispatches=19980", "dispatches=1")):
            with self.assertRaises(ValueError):
                analyze(log.replace(a, b, 1).splitlines(), version=14)
        for other in (log, tiled.replace("barriers=0", "barriers=1")):
            with self.assertRaises(ValueError):
                compare(log.splitlines(), other.splitlines())

    def test_flow(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(14))
        _, rows = analyze(log.splitlines(), version=14)
        self.assertEqual(len(rows), 17)
        self.assertEqual(rows[-1]["graph"], 200)
        for old, new in (("flow=33", "flow=25"), ("bytes=150", "bytes=166"),
                         ("graph=166", "graph=168"), ("profile phase=1 ", "profile phase=2 "),
                         ("real_sig=abcd1234", "real_sig=12345678")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=14)
        with self.assertRaisesRegex(ValueError, "midpoint replay"):
            analyze([line.replace("123456ab", "abcd1234") if "work phase=16 " in line else line
                     for line in log.splitlines()], version=14)

    def test_recovery(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(13))
        _, rows = analyze(log.splitlines(), version=13)
        self.assertEqual(rows[-1]["mid"], 680)
        for old, new in (("returns=2", "returns=1"), ("direct=260", "direct=261"),
                         ("resume=192", "resume=170"), ("mid=340", "mid=600"),
                         ("auto=1", "auto=0"), ("real_late=1", "real_late=121")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=13)

    def test_guard(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(12))
        log = log.replace("enabled=1 misses=0 maximum=0 margin=0",
                          "enabled=1 misses=1 maximum=500 margin=375", 1).replace("late=0 ", "late=1 ")
        _, rows = analyze(log.splitlines(), version=12)
        self.assertEqual(len(rows), 14)
        self.assertEqual(rows[3]["margin"], 375)
        for old, new in (("enabled=1", "enabled=0"), ("margin=375", "margin=625"),
                         ("maximum=500", "maximum=1500"), ("margin=375", "margin=370"),
                         ("misses=1", "misses=2"), ("guard phase=2", "guard phase=1")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), version=12)

    def test_adaptive(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(11))
        _, rows = analyze(log.splitlines(), lab11=True)
        self.assertEqual(len(rows), 10)
        self.assertEqual(rows[-1]["samples"], 1799)
        with self.assertRaisesRegex(ValueError, "final grids"):
            analyze([line.replace("abcd1234", "abcd5678") if "work phase=2 " in line else line
                     for line in log.splitlines()], lab11=True)
        for old, new in (("samples=479", "samples=480"), ("low=7000", "low=6999"),
                         ("median=8000", "median=9500"), ("high=9000", "high=16001"),
                         ("changes=12", "changes=0"), ("pacer phase=0", "pacer phase=1"),
                         ("delay=0", "delay=7500"), ("lighting=4", "lighting=3")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), lab11=True)

    def test_latency(self):
        log = "".join("[PresentLab] " + line + "\n" for line in fixture(10))
        _, rows = analyze(log.splitlines(), True)
        self.assertEqual(len(rows), 13)
        self.assertEqual(rows[-1]["first95"], 14000)
        for old, new in (("lighting=3", "lighting=1"), ("delay=7500", "delay=0"),
                         ("real99=32000", "real99=29000"), ("first95=30000", "first95=14000"),
                         ("latency phase=1 ", "latency phase=2 "), ("age95=12000", "age95=33000"),
                         ("distinct=120", "distinct=119"), ("hangar=500 graph", "hangar=501 graph")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(log.replace(old, new, 1).splitlines(), True)

    def setUp(self):
        self.log = "".join("[PresentLab] " + line + "\n" for line in fixture())

    def test_complete(self):
        memory, rows = analyze(self.log.splitlines())
        self.assertEqual(memory["graph"], 200)
        self.assertEqual(len(rows), 10)
        self.assertEqual(rows[1]["fps"], rows[1]["source_fps"])
        self.assertEqual(rows[-1]["mid"], 5400)
        self.assertEqual(rows[-1]["fps"], "59.941")

    def test_reject(self):
        for old, new in (("distinct_devices=1", "distinct_devices=0"),
                         ("input=import", "input=copy"), ("phase=1 ", "phase=2 "),
                         ("repeat=4", "repeat=0"), ("real=300", "real=299"),
                         ("changed=300", "changed=0"), ("mid=5400", "mid=0"),
                         ("fallback=0", "fallback=1"), ("blank=confirmed", "blank=missing"),
                         ("COMPLETE", "FAIL")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                analyze(self.log.replace(old, new, 1).splitlines())
        with self.assertRaises(ValueError):
            analyze(self.log.splitlines()[:-2])
        with self.assertRaises(ValueError):
            analyze((self.log * 2).splitlines())


if __name__ == "__main__":
    unittest.main()
