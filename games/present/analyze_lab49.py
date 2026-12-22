"""Validate the Hangar load sweep and report observed render cost and cadence."""
import argparse
import csv
import re
import sys


TARGETS = (20000, 24000, 27000, 30000, 32000)
PLAN = tuple((target, mode, flow) for target in TARGETS for mode, flow in ((0, 33), (2, 33), (2, 25)))
PAIRS = 120
MAX_ROUNDS = 24576
STAGES = ("prep", "input", "record", "cache", "send", "wait", "finish", "output", "flip")


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def analyze(lines, *, max_rounds=MAX_ROUNDS):
    require(max_rounds > 0, "max rounds must be positive")
    messages = iter(line.split("[PresentLab] ", 1)[1].strip() for line in lines
                    if "[PresentLab] " in line and "automatic only, pad unavailable" not in line)

    def take(expected):
        line = next(messages, "")
        require(line == expected, f"expected {expected!r}, got {line!r}")

    def fields(prefix, names):
        line = next(messages, "")
        require(line.startswith(prefix + " "), f"expected {prefix}, got {line!r}")
        values = {}
        for token in line[len(prefix)+1:].split():
            key, _, value = token.partition("=")
            require(key not in values, f"duplicate {prefix} field {key}")
            if key.endswith("_sig"):
                require(re.fullmatch("[0-9a-f]{8}", value), f"invalid {key}")
                values[key] = value
            else:
                require(value.isdecimal(), f"invalid {prefix} field {key}")
                values[key] = int(value)
        require(set(values) == set(names.split()), f"invalid {prefix} fields")
        return values

    marker = next(messages, "")
    resized = marker == "build=50 HANGAR RT LSFG 4.0 Vulkan+AGC3 load"
    require(resized or marker == "build=49 HANGAR RT LSFG 4.0 Vulkan+AGC3 load", "unexpected load build")
    take("variant tiled=0 barriers=1")
    take("surface=14 route=14 distinct_devices=1")
    take("route=14 input=import import_error_line=0")
    take("opening buffers=3 stride=10485760")
    mem = fields("memory", "hangar peak graph probe shared output")
    require(mem["peak"] >= mem["hangar"] > 0 and mem["graph"] and mem["probe"]
            and mem["shared"] == 20 << 20 and mem["output"] == 30 << 20, "invalid memory")
    rows, flips = [], 0
    # The initial allocation can be Flow 50 before the first scheduled phase.
    graph_bytes, mid_signatures = {}, {}
    for phase, (target, mode, flow) in enumerate(PLAN):
        height = 2160
        if resized:
            flow = 33
            height = (2160, 1440, 1080)[phase % 3]
            take(f"extent phase={phase} width={height*16//9} height={height}")
        key_graph = (flow, height)
        generated = PAIRS if mode else 0
        total = PAIRS + generated
        begin = fields("begin", "phase mode pairs repeat")
        profile = fields("profile", "phase flow bytes")
        latency = fields("latency", "phase lighting delay real50 real95 real99 first95")
        result = fields("result", "phase mode real mid hold us late dt95 dt99 max fallback")
        work = fields("work", "phase render50 render95 over mid95 age95 blocked changed distinct real_sig mid_sig")
        resident = fields("resident", "phase hangar graph")
        require(all(part["phase"] == phase for part in (begin, profile, latency, result, work, resident)),
                f"phase order at {phase}")
        require((begin["mode"], begin["pairs"], begin["repeat"], profile["flow"]) == (mode, PAIRS, 0, flow),
                f"phase plan mismatch at {phase}")
        require(resident["hangar"] == mem["hangar"]
                and 0 < resident["graph"] == profile["bytes"] == graph_bytes.setdefault(key_graph, profile["bytes"]),
                f"allocation drift at {phase}")
        require((latency["lighting"], latency["delay"]) == (3, 0)
                and 0 < latency["real50"] <= latency["real95"] <= latency["real99"]
                and 0 < latency["first95"] <= latency["real95"]
                and (mode or latency["first95"] == latency["real95"]),
                f"invalid latency at {phase}")
        require((result["mode"], result["real"], result["mid"], result["hold"], result["fallback"])
                == (mode, PAIRS, generated, 0, 0)
                and 0 < result["dt95"] <= result["dt99"] <= result["max"] <= result["us"]
                and result["late"] <= total, f"invalid presentation at {phase}")
        require(0 < work["render50"] <= work["render95"] <= latency["first95"]
                and 0 < work["age95"] <= latency["real95"] and work["over"] <= PAIRS
                and work["changed"] == PAIRS and work["distinct"] == generated
                and bool(work["mid95"]) == bool(generated), f"invalid frame measurements at {phase}")
        require(not rows or work["real_sig"] == rows[0]["real_sig"], f"source signature mismatch at {phase}")
        if generated:
            require(work["mid_sig"] == mid_signatures.setdefault(key_graph, work["mid_sig"]),
                    f"midpoint signature mismatch at {phase}")
        else:
            require(work["mid_sig"] == "00000000", f"unexpected DIRECT midpoint signature at {phase}")

        stage_values = {}
        for pct in (50, 95):
            timing = fields("stages", "phase pct n " + " ".join(STAGES))
            require((timing["phase"], timing["pct"], timing["n"]) == (phase, pct, generated),
                    f"invalid stage sample count at {phase}")
            for key in STAGES:
                value = timing[key]
                require(generated or not value, f"unexpected DIRECT stage cost at {phase}")
                if pct == 95:
                    require(value >= stage_values[f"{key}50_us"]
                            and (key == "flip" or value <= work["mid95"]), f"invalid {key} p95 at {phase}")
                stage_values[f"{key}{pct}_us"] = value
        gpu = fields("gpu", "phase valid ticks50 ticks95 ticks_sum submit_us dispatches barriers flushes words")
        require(gpu.pop("phase") == phase and gpu["valid"] == generated, f"invalid GPU sample count at {phase}")
        if generated:
            require(0 < gpu["ticks50"] <= gpu["ticks95"] <= gpu["ticks_sum"] <= gpu["submit_us"] * 101
                    and gpu["dispatches"] == 301 * generated
                    and 0 < gpu["barriers"] <= gpu["flushes"] <= gpu["dispatches"]
                    and gpu["words"] > gpu["dispatches"], f"invalid GPU telemetry at {phase}")
        else:
            require(not any(gpu.values()), f"unexpected DIRECT GPU telemetry at {phase}")
        load = fields("load", "phase target rounds real_late")
        require((load["phase"], load["target"]) == (phase, target) and load["rounds"] <= max_rounds
                and load["real_late"] <= PAIRS and (mode or load["real_late"] == result["late"]),
                f"invalid synthetic load at {phase}")
        flips += total + 1
        rows.append({
            "phase": phase, "mode": "paced" if mode else "direct", "flow": flow,
            "graph_height": height,
            "target_us": target, "load_rounds_last": load["rounds"],
            "load_max_rounds": max_rounds, "load_capped_last": int(load["rounds"] == max_rounds),
            "render50_us": work["render50"], "render95_us": work["render95"],
            "render50_delta_us": work["render50"] - target,
            "real": result["real"], "generated": generated, "elapsed_us": result["us"],
            "real_fps": f'{PAIRS * 1e6 / result["us"]:.3f}',
            "generated_fps": f'{generated * 1e6 / result["us"]:.3f}',
            "output_fps": f'{total * 1e6 / result["us"]:.3f}',
            "late_limit_us": 25025 if mode else 41708,
            "late": result["late"], "real_late_limit_us": 41708, "real_late": load["real_late"],
            "render_over": work["over"],
            "real50_us": latency["real50"], "real95_us": latency["real95"], "real99_us": latency["real99"],
            "first95_us": latency["first95"], "mid95_us": work["mid95"], "age95_us": work["age95"],
            "dt95_us": result["dt95"], "dt99_us": result["dt99"], "dt_max_us": result["max"],
            "blocked": work["blocked"], "graph_bytes": resident["graph"],
            "real_sig": work["real_sig"], "mid_sig": work["mid_sig"],
            **stage_values, **gpu,
            "gpu50_us": f'{gpu["ticks50"] / 100:.2f}',
            "gpu95_us": f'{gpu["ticks95"] / 100:.2f}',
            "residual_mean_us": f'{(gpu["submit_us"] - gpu["ticks_sum"] / 100) / generated if generated else 0:.2f}',
        })
    handoff = re.fullmatch(r"handoff buffers=3 slots=(\d+)/(\d+)/(\d+)/0 retired=(\d+) blank=confirmed",
                           next(messages, ""))
    require(handoff and sum(map(int, handoff.groups()[:3])) == flips and int(handoff[4]) == flips - 1,
            "incomplete handoff")
    take("COMPLETE requesting shell exit")
    require(next(messages, None) is None, "extra run")
    return mem, rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--max-rounds", type=int, default=MAX_ROUNDS,
                        help="iteration cap in the build under test (default %(default)s)")
    parser.add_argument("capture", nargs="?", default=sys.stdin, type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        mem, rows = analyze(args.capture, max_rounds=args.max_rounds)
    except ValueError as error:
        parser.error(str(error))
    print("Initial allocation bytes", mem, file=sys.stderr)
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
