"""Validate a paired continuous Hangar run and export its window cadence."""
import argparse
import csv
import re
import sys
from collections import Counter

from analyze_lab49 import STAGES, require
from analyze_lab51 import PLANS as BASE_PLANS, TIERS


PLANS = {**BASE_PLANS, "soak": BASE_PLANS["burst"] * 3}
WINDOW_PAIRS = 60
SOAK_COMPARISON_LABS = (54, 57, 58, 61)


class Capture:
    def __init__(self, lines):
        self.messages = (line.split("[PresentLab] ", 1)[1].strip() for line in lines
                         if "[PresentLab] " in line and "automatic only, pad unavailable" not in line)
        self.line = next(self.messages, "")

    def pop(self):
        line = self.line
        self.line = next(self.messages, "")
        return line

    def take(self, expected):
        actual = self.pop()
        require(actual == expected, f"expected {expected!r}, got {actual!r}")

    def fields(self, kind, names):
        line = self.pop()
        prefix, _, payload = line.partition(" ")
        require(prefix == kind, f"expected {kind}, got {line!r}")
        values = {}
        for token in payload.split():
            key, _, value = token.partition("=")
            require(key not in values, f"duplicate {kind} field {key}")
            if key.endswith("_sig"):
                require(re.fullmatch("[0-9a-f]{8}", value), f"invalid {kind} field {key}")
                values[key] = value
            else:
                require(re.fullmatch("[0-9]+", value), f"invalid {kind} field {key}")
                values[key] = int(value)
        require(set(values) == set(names.split()), f"invalid {kind} fields")
        return values

    def phase_fields(self, phase, kind, names):
        values = self.fields(kind, "phase " + names)
        require(values.pop("phase") == phase, f"invalid {kind} phase {phase}")
        return values


def read_windows(capture, plan, lab):
    rows, active, resident = [], TIERS[0], TIERS[0]
    pairs = WINDOW_PAIRS * len(PLANS[plan])
    for window, target in enumerate(PLANS[plan]):
        info = capture.fields("stream", "lab window target start end uhd qhd hd direct us late first max render95 mid95")
        context = f"lab {lab}, window {window}"
        require((info["lab"], info["window"], info["target"], info["start"])
                == (lab, window, target * 1000, active), f"invalid stream plan at {context}")
        first_pair = window * WINDOW_PAIRS
        last_pair = first_pair + WINDOW_PAIRS
        cursor = first_pair
        counts = Counter()
        reactions, setup_us = [], 0
        while capture.line.startswith("change "):
            change = capture.fields("change", "lab pair from to setup")
            pair, following = change["pair"], change["to"]
            require(change["lab"] == lab and cursor < pair <= last_pair
                    and (lab != 52 or pair == last_pair)
                    and change["from"] == active and following in TIERS and following != active,
                    f"invalid change at {context}")
            counts[active] += pair - cursor
            reactions.append(pair - first_pair)
            setup_us += change["setup"]
            active = following
            if pair < pairs and active:
                resident = active
            cursor = pair
        counts[active] += last_pair - cursor
        require(info["end"] == active and [counts[tier] for tier in TIERS]
                == [info[key] for key in ("uhd", "qhd", "hd", "direct")],
                f"invalid graph usage at {context}")
        generated = WINDOW_PAIRS - counts[0]
        require(0 < info["first"] <= info["max"] <= info["us"]
                and info["late"] <= WINDOW_PAIRS and info["render95"] > 0
                and bool(info["mid95"]) == bool(generated), f"invalid timing at {context}")
        rows.append({
            "lab": lab, "window": window, "target_us": info["target"],
            "start_height": info["start"], "end_height": active,
            "uhd": info["uhd"], "qhd": info["qhd"], "hd": info["hd"], "direct": info["direct"],
            "reaction_pair_offset": reactions[0] if reactions else "",
            "change_pair_offsets": " ".join(map(str, reactions)), "setup_us": setup_us,
            "real": WINDOW_PAIRS, "generated": generated, "elapsed_us": info["us"],
            "real_late": info["late"], "first_real_interval_us": info["first"],
            "max_real_interval_us": info["max"], "render95_us": info["render95"], "mid95_us": info["mid95"],
            "real_fps": f'{WINDOW_PAIRS * 1e6 / info["us"]:.3f}',
            "output_fps": f'{(WINDOW_PAIRS + generated) * 1e6 / info["us"]:.3f}',
        })
    return rows, resident


def read_summary(capture, phase, rows, memory, graph_bytes, height):
    pairs = WINDOW_PAIRS * len(rows)
    generated = sum(row["generated"] for row in rows)
    latency = capture.phase_fields(phase, "latency", "lighting delay real50 real95 real99 first95")
    result = capture.phase_fields(phase, "result", "mode real mid hold us late dt95 dt99 max fallback")
    work = capture.phase_fields(phase, "work", "render50 render95 over mid95 age95 blocked changed distinct real_sig mid_sig")
    resident = capture.phase_fields(phase, "resident", "hangar graph")
    require((result["mode"], result["real"], result["mid"], result["hold"], result["fallback"], result["us"])
            == (2, pairs, generated, 0, 0, sum(row["elapsed_us"] for row in rows))
            and result["late"] <= pairs + generated
            and 0 < result["dt95"] <= result["dt99"] <= result["max"] <= result["us"],
            f"invalid phase {phase} totals")
    require(latency["lighting"] == 3 and 0 < latency["real50"] <= latency["real95"] <= latency["real99"]
            and 0 < latency["first95"] <= latency["real95"], f"invalid phase {phase} latency")
    require(0 < work["render50"] <= work["render95"] <= latency["first95"]
            and 0 < work["age95"] <= latency["real95"] and work["over"] <= pairs
            and work["changed"] <= pairs and work["distinct"] <= generated
            and bool(work["mid95"]) == bool(generated), f"invalid phase {phase} frame measurements")
    require(resident["hangar"] == memory["hangar"] and
            0 < resident["graph"] == graph_bytes.setdefault(height, resident["graph"]),
            f"invalid phase {phase} resident allocation")

    stage50 = {}
    for pct in (50, 95):
        stages = capture.phase_fields(phase, "stages", "pct n " + " ".join(STAGES))
        require((stages.pop("pct"), stages.pop("n")) == (pct, generated)
                and (generated or not any(stages.values())), f"invalid phase {phase} stage samples")
        if pct == 50:
            stage50 = stages
        else:
            require(all(stage50[key] <= value and (key == "flip" or value <= work["mid95"])
                        for key, value in stages.items()), f"invalid phase {phase} stage timing")
    gpu = capture.phase_fields(phase, "gpu", "valid ticks50 ticks95 ticks_sum submit_us dispatches barriers flushes words")
    require(gpu["valid"] == generated and gpu["dispatches"] == 301 * generated,
            f"invalid phase {phase} GPU samples")
    if generated:
        require(0 < gpu["ticks50"] <= gpu["ticks95"] <= gpu["ticks_sum"] <= gpu["submit_us"] * 101
                and 0 < gpu["barriers"] <= gpu["flushes"] <= gpu["dispatches"]
                and gpu["words"] > gpu["dispatches"], f"invalid phase {phase} GPU telemetry")
    else:
        require(not any(gpu.values()), f"unexpected phase {phase} DIRECT GPU telemetry")
    return pairs + generated + 1, {
        "first_latency95_us": latency["first95"],
        "real_latency95_us": latency["real95"],
        "output_interval95_us": result["dt95"],
        "render95_us": work["render95"],
        "mid95_us": work["mid95"],
    }


def analyze_capture(lines, plan):
    capture = Capture(lines)
    builds = {
        "build=52 HANGAR RT LSFG 4.0 Vulkan+AGC3 continuous": (52,53),
        "build=54 HANGAR RT LSFG 4.0 Vulkan+AGC3 recovery": (53,54),
        "build=54 HANGAR RT LSFG 4.0 Vulkan+AGC3 solo": (54,),
        **{f"build={lab} HANGAR RT LSFG 4.0 native AGC presenter": (lab,)
           for lab in (56, 57, 58, 59, 61)},
    }
    labs = builds.get(capture.pop())
    require(labs, "unexpected controller build")
    require(plan != "soak" or (len(labs) == 1 and labs[0] in (*SOAK_COMPARISON_LABS, 59)),
            "soak requires standalone Lab54, Lab57, Lab58, Lab59 or Lab61")
    native = labs[0] >= 56
    for marker in (
        "variant tiled=0 barriers=1",
        "surface=56 route=14 presenter=AGC" if native else "surface=14 route=14 distinct_devices=1",
        "route=14 input=shared import_error_line=0" if native else "route=14 input=import import_error_line=0",
        "opening buffers=3 stride=10485760",
    ):
        capture.take(marker)
    if native:
        for h in (1080,1440,2160):
            capture.take(f"conversion lab=55 height={h} pass=1")
    memory = capture.fields("memory", "hangar peak graph probe shared output")
    require(memory["peak"] >= memory["hangar"] > 0 and memory["graph"] > 0 and memory["probe"] > 0
            and memory["shared"] == 20 << 20 and memory["output"] == 30 << 20, "invalid memory")
    rows, summaries, graph_bytes, flips = [], [], {}, 0
    for phase, lab in enumerate(labs):
        begin = capture.phase_fields(phase, "begin", "mode pairs repeat")
        profile = capture.phase_fields(phase, "profile", "flow bytes")
        require(begin == {"mode": 2, "pairs": WINDOW_PAIRS * len(PLANS[plan]), "repeat": 0},
                f"invalid phase {phase} plan")
        require(profile["flow"] == 33 and
                0 < profile["bytes"] == graph_bytes.setdefault(TIERS[0], profile["bytes"]),
                f"invalid phase {phase} profile")
        windows, height = read_windows(capture, plan, lab)
        phase_flips, summary = read_summary(capture, phase, windows, memory, graph_bytes, height)
        flips += phase_flips
        rows.extend(windows)
        summaries.append(summary)
    handoff = re.fullmatch(r"handoff buffers=3 slots=(\d+)/(\d+)/(\d+)/0 retired=(\d+) blank=confirmed",
                           capture.pop())
    require(handoff and sum(map(int, handoff.groups()[:3])) == flips and int(handoff[4]) == flips - 1,
            "invalid handoff")
    capture.take("COMPLETE requesting shell exit")
    require(not capture.line, "extra run")
    return rows, summaries


def analyze(lines, plan):
    rows, _ = analyze_capture(lines, plan)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", choices=PLANS)
    parser.add_argument("capture", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        rows = analyze(args.capture, args.plan)
    except ValueError as error:
        parser.error(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
