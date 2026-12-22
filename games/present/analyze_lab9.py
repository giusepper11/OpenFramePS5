"""Validate one Lab 9–30 console run and write a phase table to stdout."""
import csv
from itertools import chain
import math
import re
import sys


PLAN = [(2, 120, 0), (0, 300, 0), (2, 300, 0), (2, 300, 0), (0, 300, 0),
        (2, 300, 4), (2, 300, 2), (0, 300, 1), (2, 300, 1), (2, 5400, 0)]


PLAN10 = [
    (2, 120, 0, 3, 7500),
    (0, 240, 0, 3, 7500),
    (2, 240, 0, 3, 7500),
    (2, 240, 0, 3, 8500),
    (2, 240, 0, 3, 9500),
    (2, 240, 0, 3, 11000),
    (2, 240, 0, 1, 7500),
    (2, 240, 0, 1, 14000),
    (2, 240, 4, 3, 7500),
    (2, 240, 4, 1, 7500),
    (2, 240, 1, 1, 7500),
    (2, 240, 1, 1, 0),
    (2, 1800, 0, 1, 14000),
]


PLAN11 = [
    (2, 120, 0, 3, 7500),
    (2, 480, 0, 3, 7500),
    (2, 480, 0, 3, 0),
    (2, 240, 0, 1, 14000),
    (2, 240, 0, 1, 0),
    (2, 480, 0, 4, 7500),
    (2, 480, 0, 4, 0),
    (2, 240, 4, 3, 7500),
    (2, 240, 4, 3, 0),
    (2, 1800, 0, 3, 0),
]


PLAN12 = [
    (2, 120, 0, 3, 7500, 0),
    (2, 480, 0, 3, 7500, 0),
    (2, 480, 0, 3, 0, 0),
    (2, 480, 0, 3, 0, 1),
    (2, 240, 0, 1, 14000, 0),
    (2, 240, 0, 1, 0, 0),
    (2, 240, 0, 1, 0, 1),
    (2, 480, 0, 4, 7500, 0),
    (2, 480, 0, 4, 0, 0),
    (2, 480, 0, 4, 0, 1),
    (2, 240, 4, 3, 7500, 0),
    (2, 240, 4, 3, 0, 0),
    (2, 240, 4, 3, 0, 1),
    (2, 1800, 0, 3, 0, 1),
]
PLAN13 = [
    (2, 120, 0, 3, 7500, 0),
    (2, 300, 0, 3, 7500, 0),
    (2, 300, 0, 3, 7500, 1),
    (2, 300, 4, 3, 7500, 0),
    (2, 300, 4, 3, 7500, 1),
    (2, 600, 300, 3, 7500, 0),
    (2, 600, 300, 3, 7500, 1),
    (2, 1200, 300, 3, 7500, 1),
]
PLAN14 = [
    (2, pairs, repeat, 3, delay, flow)
    for flow in (50, 33, 25)
    for pairs, repeat, delay in ((60, 0, 7500), (240, 0, 7500), (240, 0, 10500),
                                 (240, 4, 7500), (300, 300, 7500))
] + [(2, 900, 0, 3, 10500, 25), (2, 240, 0, 3, 7500, 50)]
PLAN15 = [(2, 120, 0, 3, 7500, step, flow) for flow in (50, 33, 25) for step in (2, 8)]
PLAN16 = [
    (2, pairs, repeat, 3, 0 if auto else 7500, auto, auto, 33)
    for pairs, repeat, auto in (
        (120, 0, 0), (300, 0, 0), (300, 0, 1), (300, 4, 0), (300, 4, 1),
        (600, 300, 0), (600, 300, 1), (900, 0, 1), (5400, 300, 1))
]
PLAN25 = [(2, 120, 3 if i in (1, 2) else 1, 0, 7500, 0, 0, 0 if i < 6 else 33)
          for i in range(12)]
PLAN26 = [(2, 120, 0, 0, 7500, 0, 0, 33)] * 3
PLAN27 = [(2, 48, 0, 0, 7500, 0, 0, 33)] * 6
PLAN28 = [PLAN27[0]] * 8
PLAN29 = [(2, 90 if i < 6 else 300, 0, 0, delay, 0, 0, 33)
          for i, delay in enumerate((7500, 16000, 18000, 20000, 21000, 22000, 7500, 16000, 0, 0))]
PLAN30 = [(2, 420, 0, 0, 0, 0, 0, 33)] * 2
PLANS = {30: PLAN30, 29: PLAN29, 28: PLAN28, 27: PLAN27, 26: PLAN26, 25: PLAN25, 9: PLAN, 10: PLAN10, 11: PLAN11, 12: PLAN12, 13: PLAN13, 14: PLAN14,
         15: PLAN15, 16: PLAN16, 17: PLAN16[:-1], 18: PLAN16[:-1], 19: PLAN16[:-1], 20: PLAN16[:-1], 23: PLAN16[:-1]}
KINDS = {30: "variable X2", 29: "X2 latency", 28: "X2 occlusion", 27: "fractional quality", 26: "X2 X3 X4", 25: "display", 9: "benchmark", 10: "latency", 11: "adaptive", 12: "guarded", 13: "recovery",
         14: "flow", 15: "quality", 16: "integrated", 17: "portable", 18: "pacing", 19: "interpolation", 20: "generation", 23: "capture"}
GRAPH50_HEIGHTS = (2160, 1440, 1080)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def analyze(lines, lab10=False, *, lab11=False, version=None):
    messages = iter(line.split("[PresentLab] ", 1)[1].strip() for line in lines
                    if "[PresentLab] " in line and "automatic only, pad unavailable" not in line)

    def take(prefix):
        line = next(messages, "")
        require(line.startswith(prefix), f"expected {prefix}, got {line!r}")
        return line[len(prefix):]

    def fields(prefix, names):
        values = {}
        for entry in take(prefix + " ").split():
            key, _, value = entry.partition("=")
            require(key not in values, f"duplicate {key}")
            if key.endswith("_sig") or (prefix == "multi" and key in ("first", "second", "third")):
                require(re.fullmatch("[0-9a-f]{8}", value), "invalid signature")
                values[key] = value
            else:
                require(value.isdecimal(), f"invalid {key}")
                values[key] = int(value)
        require(set(values) == set(names.split()), f"invalid {prefix} fields")
        return values

    if version is None:
        version = 11 if lab11 else 10 if lab10 else 9
    first = next(messages, "")
    synthetic = first == "synthetic linear RGB 0..7.5, FP16 H=1, 4K graph, 1080p SDR output"
    if synthetic:
        require(version in (14, 15), "unexpected FP16 experiment")
    else:
        messages = chain((first,), messages)
    build = take(f"build={version} ")
    native55 = version == 55
    graph50 = version in (50,55)
    if native55:
        require(build == "HANGAR RT LSFG 4.0 native AGC quality", "invalid native quality build")
        version = 15
    elif graph50:
        require(build in ("HANGAR RT LSFG 4.0 Vulkan+AGC3 timing", "HANGAR RT LSFG 4.0 Vulkan+AGC3 quality"),
                "invalid Lab 50 workload")
        version = 15 if build.endswith("quality") else 14
    visual = version in (33, 40)
    replay = version == 32 or visual
    scores = []
    if version == 41:
        kind = "live OGM X2"
        version = 29  # Live Sponza uses the same deadline sweep and confirmations.
    elif replay:
        kind = "OGM X2" if version == 40 else "visual X2" if visual else "SDR replay X2"
        version = 30
    elif version == 31:
        kind = "UHD fixture X2"
        version = 30  # Same producer route, schedule and display counters.
    else:
        kind = KINDS[version]
    scene = build.split(" LSFG ", 1)[0]
    if replay:
        require(scene == "CAPTURE", "missing replay input")
    elif version in (25, 26, 27, 28, 29, 30):
        require(scene == "SPONZA", "unknown display source")
    elif version == 23:
        require(scene == "MIXED", "missing application switch")
    else:
        require(scene == "HANGAR RT" or (version >= 17 and scene == "SPONZA"), "unknown viewer")
    v3 = graph50 or (version in (14, 15) and not synthetic and build == f"HANGAR RT LSFG 4.0 Vulkan+AGC3 {kind}")
    if v3:
        variant = fields("variant", "tiled barriers")
        require(all(v in (0, 1) for v in variant.values()), "invalid AGC variant")
        if version == 15 or graph50:
            require(variant == {"tiled": 0, "barriers": 1}, "workload requires scheduled linear AGC")
    v2 = v3 or (version == 14 and not synthetic and build == "HANGAR RT LSFG 4.0 Vulkan+AGC2 flow")
    agc = v2 or (version == 14 and not synthetic and build == "HANGAR RT LSFG 4.0 Vulkan+AGC flow")
    require(agc or build == f"{scene} LSFG 4.0 dual Vulkan {kind}", "build mismatch")
    if native55:
        take("surface=55 route=15 presenter=AGC")
        take("route=15 input=shared import_error_line=0")
    else:
        take(f"surface={version} route={version} distinct_devices=1")
        take(f"route={version} input=import import_error_line=0")
    take("opening buffers=3 stride=10485760")
    if native55:
        for h in (1080,1440,2160):
            take(f"conversion lab=55 height={h} pass=1")
    renderer = "renderer" if version >= 17 else "hangar"
    mem = fields("memory", f"{renderer} peak graph probe shared output")
    require(mem["peak"] >= mem[renderer] > 0 and mem["graph"] and mem["probe"]
            and mem["shared"] == 20 << 20 and mem["output"] == 30 << 20, "invalid memory")
    rows = []
    flips = 0
    plan = [(2, 60, 0, 0, 0, 0, 0, 33)] * 2 if replay else PLANS[version]
    if graph50:
        cases = [(2, pairs, 0, 3, 7500, 33) for pairs in (60, 240)]
        if version == 15:
            cases = [(2, 120, 0, 3, 7500, step, 33) for step in (2, 8)]
        plan = cases * len(GRAPH50_HEIGHTS)
    if visual:
        plan += [(2, 30, 0, 0, 0, 0, 0, 33)] * 2
    targets = (30,) if replay else (30, 25, 30, 20, 30, 15, 30)
    sizes = {33 if version >= 16 else 50: mem["graph"]}
    extent_sizes = {}
    real_grids, mid_grids = {}, {}
    rates = []
    fractions = []
    references = {}
    selected = 33
    for index, (mode, pairs, repeat, *settings) in enumerate(plan):
        if graph50:
            extent = fields("extent", "phase width height")
            height = GRAPH50_HEIGHTS[index // 2]
            require((extent["phase"], extent["width"], extent["height"]) == (index, height * 16 // 9, height),
                    "graph extent plan mismatch")
        start = fields("begin", "phase mode pairs repeat")
        if graph50:
            start.update(graph_width=extent["width"], graph_height=extent["height"])
        if version >= 17:
            start["scene"] = scene
            if version == 23:
                start["scene"] = "SPONZA" if index < 3 else "DRIFT GATE"
            if scene in ("SPONZA", "MIXED"):
                settings[0] = 0
        if version >= 14:
            profile = fields("profile", "phase flow bytes")
            flow = settings.pop()
            if version == 25 and not flow:
                flow = selected
            require(profile["phase"] == index and profile["flow"] == flow, "flow plan mismatch")
            graph_size = extent_sizes.setdefault(height, profile["bytes"]) if graph50 else sizes.setdefault(flow, profile["bytes"])
            require(0 < profile["bytes"] == graph_size, "graph size drift")
            start.update(profile)
        if version == 30:
            size = pairs if replay else 60
            gaps = size - 1
            for window, target in enumerate(targets):
                r = fields("rate", "phase window target duration span one two three longer "
                           "spaced recovery first endpoint")
                require((r["phase"], r["window"], r["target"]) == (index, window, target)
                        and r["one"] + r["two"] + r["three"] + r["longer"] == size*2,
                        "invalid variable-rate window")
                require(r["duration"] and r["span"] and r["spaced"] <= (size if index else 0)
                        and r["recovery"] <= size-9 and 0 < r["first"] <= r["endpoint"],
                        "invalid variable-rate measurements")
                require(abs(r["span"] * target - gaps * 1001000) < gaps * 100100,
                        "source clock outside test range")
                r.update(source_fps=f'{gaps*1e6/r["span"]:.3f}', fps=f'{2*size*1e6/r["duration"]:.3f}')
                rates.append(r)
        if visual:
            regions = [0] if index < 2 else [1, 2, 3]
            if index % 2:
                regions += [4, 5]
            for region in regions:
                v = fields("visual", "phase region frames samples error blend large blend_large")
                n = v["samples"]
                limit = pairs * {4: 26*7, 5: 38*22}.get(region, 32400)
                require((v["phase"], v["region"], v["frames"]) == (index, region, pairs)
                        and 0 < n <= limit, "invalid visual coverage")
                if index < 2:
                    require(not v["blend"] and not v["blend_large"], "unexpected reference")
                elif region in (1, 4, 5):
                    require(n == limit, "incomplete reference grid")
                for key, tail in (("error", "large"), ("blend", "blend_large")):
                    k = v[tail]
                    require(k <= n and 73*k <= v[key] <= 765*k + 72*(n-k), "invalid error totals")
                scores.append(dict(phase=index, clip=("outdoor", "garage")[index % 2],
                                   measure="deviation" if index < 2 else "holdout",
                                   region=("stable", "all", "motion", "edge", "bars", "map")[region],
                                   frames=pairs, samples=n, mae=f'{v["error"]/(3*n):.4f}',
                                   blend_mae=f'{v["blend"]/(3*n):.4f}' if index >= 2 else "",
                                   large_pct=f'{100*v["large"]/n:.4f}',
                                   blend_large_pct=f'{100*v["blend_large"]/n:.4f}' if index >= 2 else ""))
        if version in (29, 30):
            deadline = fields("deadline", "phase feedback wake95 queue05 prime_late")
            require(deadline["phase"] == index and deadline["feedback"] == int(not settings[1])
                    and deadline["prime_late"] <= 2, "invalid deadline plan")
            start.update(deadline)
        if version == 15:
            quality = fields("quality", "phase step frames samples error blend large squared ref_sig")
            detail = fields("detail", "phase edges gradient loss moving echo")
            reflection = fields("reflection", "phase reflected reflection temporal variation")
            require(all(part["phase"] == index for part in (quality, detail, reflection)),
                    "quality phase order")
            start.update({**quality, **detail, **reflection})
            n = start["samples"]
            require(start["step"] == settings.pop() and start["frames"] == pairs
                    and n == 8040*pairs, "quality plan mismatch")
            require(0 < start["error"] <= 765*n and 0 < start["blend"] <= 765*n
                    and start["error"] <= start["squared"] <= 255*start["error"]
                    and start["large"]*96 <= start["error"] and start["large"] <= n,
                    "invalid RGB totals")
            require(start["loss"] <= start["edges"] <= n and start["echo"] <= start["moving"] <= n
                    and 0 < start["temporal"] <= start["reflected"] <= n
                    and start["reflection"] <= start["error"] and start["edges"] and start["moving"]
                    and start["gradient"] <= 510*start["edges"]
                    and start["variation"] <= 510*start["temporal"], "invalid quality masks")
            if index >= 2:
                require(all(start[k] == rows[index%2][k] for k in
                            ("ref_sig", "blend", "edges", "moving", "reflected", "temporal")),
                        "reference mismatch")
            for key, value in {
                "mae": start["error"]/(3*n), "blend_mae": start["blend"]/(3*n),
                "psnr_db": 10*math.log10(255**2*3*n/start["squared"]),
                "large_pct": 100*start["large"]/n,
                "gradient_mae": start["gradient"]/start["edges"],
                "loss_pct": 100*start["loss"]/start["edges"],
                "echo_pct": 100*start["echo"]/start["moving"],
                "reflection_mae": start["reflection"]/(3*start["reflected"]),
                "variation_mae": start["variation"]/start["temporal"],
            }.items():
                start[key] = f"{value:.4f}"
        if version == 16:
            start["checkpoints"] = 0
            if pairs == 5400:
                for source in range(900, pairs+1, 900):
                    sample = fields("sample", "phase id entries returns hangar graph")
                    require(sample["phase"] == index and sample["id"] == source,
                            "checkpoint order")
                    require(sample["entries"] == sample["returns"] == source//300,
                            "incomplete checkpoint recovery")
                    require(all(sample[k] == mem[k] for k in ("hangar", "graph")),
                            "checkpoint allocation drift")
                    start["checkpoints"] += 1
        if version in (13, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            rec = fields("recovery", "phase auto direct entries returns enter resume real_late")
            require(rec["phase"] == index and rec["auto"] == settings.pop(), "recovery plan")
            require(rec["real_late"] <= pairs and rec["entries"] == rec["returns"]
                    and rec["entries"] <= rec["direct"] < pairs, "incomplete recovery")
            if rec["auto"] and repeat == 300:
                if version >= 18:
                    require(rec["resume"] >= 192, "recovery before twelve light inputs")
                require(rec["entries"] == pairs//300 and 61 <= rec["enter"] <= 180
                        and 181 <= rec["resume"] <= 300
                        and rec["direct"] >= rec["resume"]-rec["enter"], "missing load cycle")
            else:
                require(not any(rec[k] for k in ("direct", "entries", "enter", "resume")),
                        "unexpected mode change")
            start.update(rec)
        if version in (11, 12, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            pacer = fields("pacer", "phase samples low median high changes")
            require(pacer["phase"] == index and pacer["samples"] == pairs-1-start.get("direct", 0)
                    and 7000 <= pacer["low"] <= pacer["median"] <= pacer["high"] <= (22000 if version in (29, 30) else 16000)
                    and pacer["changes"] < pacer["samples"]
                    and bool(pacer["changes"]) == (pacer["low"] != pacer["high"]), "invalid pacer")
            if settings[1]:
                require(pacer["low"] == pacer["high"] == settings[1], "fixed delay changed")
            elif version in (29, 30):
                require(7500 <= pacer["low"] <= 16000 <= pacer["high"] <= 20000
                        and all(pacer[k] % 500 == 0 for k in ("low", "median", "high")),
                        "invalid deadline feedback")
            else:
                require(pacer["low"] <= 7500, "invalid initial delay")
            start.update(pacer)
        if version in (12, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            guard = fields("guard", "phase enabled misses maximum margin")
            require(guard["phase"] == index and guard["enabled"] == settings.pop(),
                    "guard plan mismatch")
            require(guard["margin"] <= guard["maximum"] <= 1500
                    and guard["maximum"] % 125 == guard["margin"] % 125 == 0
                    and guard["misses"] <= (pacer["samples"]-1)*guard["enabled"]
                    and guard["maximum"] <= 500*guard["misses"]
                    and (not guard["misses"] or guard["maximum"] >= 500), "invalid margin")
            start.update(guard)
        if version >= 10:
            timing = fields("latency", "phase lighting delay real50 real95 real99 first95")
            require(timing["phase"] == index and [timing["lighting"], timing["delay"]] == settings,
                    "latency plan mismatch")
            require(0 < timing["real50"] <= timing["real95"] <= timing["real99"]
                    and 0 < timing["first95"] <= timing["real95"]
                    and (mode or timing["first95"] == timing["real95"]), "invalid latency")
            start.update(timing)
        result = fields("result", "phase mode real mid hold us late dt95 dt99 max fallback")
        work = fields("work", "phase render50 render95 over mid95 age95 blocked changed distinct real_sig mid_sig")
        end = fields("resident", f"phase {renderer} graph")
        if v2:
            stages = "prep input record cache send wait finish output flip"
            for pct in (50, 95):
                sample = fields("stages", "phase pct n " + stages)
                require((sample["phase"], sample["pct"], sample["n"]) == (index, pct, pairs),
                        "AGC stage sample mismatch")
                for key in stages.split():
                    value = sample[key]
                    if pct == 95:
                        require(value >= work[key+"50"], "AGC percentile order")
                        require(key == "flip" or value <= work["mid95"], "AGC stage exceeds MID")
                    work[key+str(pct)] = value
        if v3:
            counters = fields("gpu", "phase valid ticks50 ticks95 ticks_sum submit_us dispatches barriers flushes words")
            require(counters.pop("phase") == index, "GPU phase order")
            valid = counters["valid"]
            ticks = counters["ticks_sum"]
            require(valid == pairs and 0 < counters["ticks50"] <= counters["ticks95"] <= ticks
                    and ticks <= counters["submit_us"] * 101, "missing or inconsistent GPU timestamps")
            require(counters["dispatches"] == pairs * (333 if flow == 50 else 301)
                    and 0 < counters["barriers"] <= counters["flushes"] <= counters["dispatches"]
                    and counters["words"] > counters["dispatches"], "invalid GPU graph counts")
            work.update(counters, tiled=variant["tiled"], scheduled=variant["barriers"],
                        gpu50_us=f'{counters["ticks50"]/100:.2f}',
                        gpu95_us=f'{counters["ticks95"]/100:.2f}',
                        residual_mean_us=f'{(counters["submit_us"] - ticks/100)/valid:.2f}')
        require(all(part["phase"] == index for part in (start, result, work, end)), "phase order")
        require(start["mode"] == result["mode"] == mode and start["pairs"] == pairs
                and start["repeat"] == repeat, "workload mismatch")
        mid = pairs-start.get("direct", 0) if mode else 0
        if 19 <= version <= 25 or version in (29, 30):
            history = fields("interpolation", "phase completed seeded")
            require(history["phase"] == index and history["completed"] == mid
                    and history["seeded"] == 1 + start["returns"], "invalid interpolation history")
            start.update(history)
        if 20 <= version <= 25 or version in (29, 30):
            stream = fields("generation", "phase confirmed midpoints direct ready")
            require(stream["phase"] == index and stream["confirmed"] == pairs
                    and stream["midpoints"] == mid and stream["direct"] == start["direct"]
                    and stream["ready"] == 1, "incomplete generation stream")
            start.update(stream)
        if version == 23:
            capture = fields("capture", "phase lab frames verified ticks span")
            lab = 21 if index < 3 else 22 if index < 7 else 23
            frames = 0 if lab == 21 else pairs + 1
            span = capture["span"]
            require(capture["phase"] == index and capture["lab"] == lab
                    and capture["frames"] == capture["verified"] == frames
                    and capture["ticks"] == span * 30 // 1000000, "invalid capture")
            if lab == 23:
                require(span > 0 and abs(span - result["us"]) < 250000, "invalid live clock")
            elif lab == 22:
                require(span == (pairs * 1000000 + 29) // 30, "invalid replay clock")
                # Independent Drift Gate executable, 48 sampled output pixels.
                require(work["real_sig"] == {300: "559a76e2", 600: "99b2b76a"}[pairs],
                        "Drift Gate reference mismatch")
            else:
                require(span == 0, "unexpected capture clock")
            start.update(capture)
        if version == 25:
            display = fields("display", "phase lab width height fps budget work next")
            lab = 24 if index < 6 else 25
            width = 1920 if lab == 24 else (1280, 1600, 1920)[(index-6)//2]
            target = 60 if lab == 24 or index % 2 else 30
            cost = work["render95"] + work["mid95"]
            selected = flow
            if cost >= 13500:
                selected = 33 if flow == 50 else 25
            elif cost <= 11500:
                selected = 33 if flow == 25 else 50
            require(display == dict(phase=index, lab=lab, width=width, height=width*9//16,
                                    fps=target, budget=13500, work=cost, next=selected),
                    "display policy mismatch")
            require(real_grids.setdefault(width, work["real_sig"]) == work["real_sig"]
                    and mid_grids.setdefault((width, flow), work["mid_sig"]) == work["mid_sig"],
                    "mode replay mismatch")
            if lab == 25:
                require(abs(result["us"] * target - 2000000 * pairs) <= 100000 * pairs,
                        "output cadence mismatch")
            display["target_fps"] = display.pop("fps")
            start.update(display)
        if version in (26, 27, 28):
            multi = fields("multi", "phase factor unique first second third p1 p2 p3")
            factor = 2 if version == 28 else index % 3 + 2
            mid = pairs * (factor - 1)
            require(multi["phase"] == index and multi["factor"] == factor
                    and multi["unique"] == pairs, "incomplete phase sweep")
            grids = [multi[key] for key in ("first", "second", "third")]
            require(len(set(grids[:factor-1])) == factor-1
                    and grids[factor-2] == work["mid_sig"]
                    and all(v == "00000000" for v in grids[factor-1:]),
                    "invalid fractional grids")
            require(all((multi[f"p{i}"] > 0) == (i < factor) for i in range(1, 4)),
                    "missing fraction timing")
            require(real_grids.setdefault(index//(4 if version == 28 else 3), work["real_sig"]) == work["real_sig"]
                    and (factor != 4 or grids[1] == rows[index-2]["first"]), "replay mismatch")
            start.update(multi)
        if version == 28:
            correction = fields("correction", "phase filter")
            require(correction == dict(phase=index, filter=index%4), "incorrect X2 filter")
        if version in (27, 28):
            step = 12 if index < (4 if version == 28 else 3) else 48
            for part in range(1, factor):
                q = fields("fraction", "phase step part frames samples error blend moving echo ref_sig")
                panel = fields("panel", "phase part covered cover_error revealed reveal_error")
                n = pairs * 16080
                changed = pairs * 30 * ((24 * part // factor + 3) // 8)
                require(q["phase"] == panel["phase"] == index and q["step"] == step
                        and q["part"] == panel["part"] == part and q["frames"] == pairs
                        and q["samples"] == n, "invalid reference schedule")
                require(q["echo"] <= q["moving"] <= n and q["moving"] > 0
                        and 0 < q["error"] <= 765*n and 0 < q["blend"] <= 765*n,
                        "invalid fraction errors")
                require(panel["covered"] == panel["revealed"] == changed
                        and max(panel["cover_error"], panel["reveal_error"]) <= 765*changed
                        and panel["cover_error"] + panel["reveal_error"] <= q["error"],
                        "invalid visibility samples")
                key = (step, step * part // factor)
                require(references.setdefault(key, (q, panel))[0]["ref_sig"] == q["ref_sig"],
                        "reference replay mismatch")
                if version == 28:
                    baseline = references[key][0]
                    require(all(q[k] == baseline[k] for k in ("moving", "blend")),
                            "X2 endpoints changed")
                if factor == 4 and part == 2:
                    a, b = references[key]
                    require(all(a[k] == q[k] for k in ("error", "blend", "moving", "echo"))
                            and all(b[k] == panel[k] for k in ("cover_error", "reveal_error")),
                            "half-step quality mismatch")
                fractions.append(dict(factor=factor, **{**q, **panel},
                                      mae=f'{q["error"]/(3*n):.4f}',
                                      blend_mae=f'{q["blend"]/(3*n):.4f}',
                                      echo_pct=f'{100*q["echo"]/q["moving"]:.4f}',
                                      cover_mae=f'{panel["cover_error"]/(3*changed):.4f}',
                                      reveal_mae=f'{panel["reveal_error"]/(3*changed):.4f}'))
        if version == 28:
            fractions[-1].update(filter=correction["filter"], mid95=work["mid95"],
                                 late=result["late"], dt95=result["dt95"], us=result["us"],
                                 real_sig=work["real_sig"], mid_sig=work["mid_sig"])
        count = mid + pairs
        require(result["real"] == pairs and result["mid"] == mid and not result["hold"]
                and result["us"] and not result["fallback"], "invalid presentation")
        require(0 < result["dt95"] <= result["dt99"] <= result["max"]
                and result["late"] <= count and 0 < work["render50"] <= work["render95"]
                and work["over"] <= pairs, "invalid timing")
        require(0 < work["changed"] <= pairs and work["distinct"] <= mid
                and bool(work["mid95"]) == bool(mid) and bool(work["distinct"]) == bool(mid),
                "invalid grid or midpoint counts")
        if version >= 10:
            # A pixel-art source may hold a game tick or repeat sampled colors.
            # Verify every Drift Gate source grid against its publication above.
            require(work["distinct"] == mid, "incomplete midpoint grid changes")
            if version != 23 or index < 3:
                require(work["changed"] == pairs, "incomplete grid changes")
            require(0 < work["age95"] <= start["real95"]
                    and work["render95"] <= start["first95"], "inconsistent frame timing")
            require(end[renderer] == mem[renderer] and end["graph"] == start.get("bytes", mem["graph"]),
                    "allocation drift")
        if version in (29, 30):
            require(start["direct"] == 0 and start["prime_late"] <= result["late"]
                    and start["queue05"] <= result["max"] and start["wake95"] <= result["us"],
                    "invalid X2 timing")
            start["steady_late"] = result["late"] - start["prime_late"]
        if version == 30:
            current = rates[-len(targets):]
            require(sum(r["duration"] for r in current) == result["us"]
                    and sum(size*2-r["one"] for r in current) == result["late"]
                    and not work["blocked"], "inconsistent variable-rate totals")
        if replay:
            require(not index or rows[-1]["real_sig"] != work["real_sig"], "repeated replay endpoint")
            if visual:
                if index >= 2:
                    require(rows[index-2]["real_sig"] == work["real_sig"], "different clip endpoint")
                for score in scores[-len(regions):]:
                    score.update(fps=rates[-1]["fps"], late=result["late"], mid95=work["mid95"],
                                 real_sig=work["real_sig"], mid_sig=work["mid_sig"])
            rates[-1].update({key: work[key] for key in
                              ("changed", "distinct", "mid95", "real_sig", "mid_sig")})
        elif version in (14, 29, 30) or graph50:
            source = (pairs, start.get("step")) if graph50 else pairs
            require(real_grids.setdefault(source, work["real_sig"]) == work["real_sig"],
                    "source grid changed")
            graph = (source, height) if graph50 else (pairs, flow)
            require(mid_grids.setdefault(graph, work["mid_sig"]) == work["mid_sig"],
                    "midpoint replay changed")
        if version in (12, 16, 17, 18, 19, 20, 23, 25, 26, 27, 28, 29, 30):
            require(start["misses"] <= result["late"], "excess guard events")
        if ((version in (13, 16, 17, 18, 19, 20, 23) and index in (2, 4, 6))
                or (version == 11 and index in (2, 4, 6, 8))
                or (version == 12 and 1 < index <= 12 and index % 3 != 1)):
            require(all(work[k] == rows[-1][k] for k in ("real_sig", "mid_sig")),
                    "fixed and adaptive final grids differ")
        flips += count + 1
        rows.append({**start, **result, **work, **end,
                     "fps": f'{count * 1e6 / result["us"]:.3f}',
                     "source_fps": f'{pairs * 1e6 / result["us"]:.3f}'})
    handoff = re.fullmatch(r"(\d+)/(\d+)/(\d+)/0 retired=(\d+) blank=confirmed",
                           take("handoff buffers=3 slots="))
    require(handoff and sum(map(int, handoff.groups()[:3])) == flips
            and int(handoff[4]) == flips - 1, "incomplete handoff")
    take("COMPLETE requesting shell exit")
    require(next(messages, None) is None, "extra run")
    if version in (27, 28):
        expected = 2 if version == 28 else 10
        require(len({q["ref_sig"] for q, _ in references.values()}) == expected,
                "missing reference diversity")
        return mem, fractions
    if visual:
        return mem, scores
    if agc:
        for row in rows:
            row["native_agc"] = 3 if v3 else 2 if v2 else 1
    if synthetic:
        for row in rows:
            row["synthetic_fp16"] = 1
    return mem, rates if version == 30 else rows


if __name__ == "__main__":
    try:
        versions = sorted([*PLANS, 31, 32, 33, 40, 41, 50, 55])
        require(not sys.argv[1:] or sys.argv[1:] in [[f"--lab{v}"] for v in versions],
                "usage: analyze_lab9.py [" + "|".join(f"--lab{v}" for v in versions) + "]")
        memory, phases = analyze(sys.stdin, version=int(sys.argv[1][5:]) if sys.argv[1:] else 9)
    except ValueError as error:
        sys.exit(str(error))
    print("Initial allocation bytes", memory, file=sys.stderr)
    writer = csv.DictWriter(sys.stdout, fieldnames=phases[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(phases)
