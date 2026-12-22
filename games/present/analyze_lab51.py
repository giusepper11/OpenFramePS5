"""Check the dynamic graph decisions against measured window telemetry."""
import argparse
import csv
import re
import sys

PLANS = {
    "normal": [0] * 6,
    "ramp": [0,20,24,25,25,25,27,27,27,30,30,32,25,25,24,24,20,20,20,20,20,0],
    "burst": [20,32,20,30,24,20,27,27,20,20,20,20,20,20,20,0],
}
TIERS = (2160, 1440, 1080, 0)


def decide(active, stable, render, late):
    level = TIERS.index(active)
    limit = sum(render >= t for t in (24500, 26000, 28000))
    if late > 1:
        limit = max(limit, min(3, level + 1))
    if limit > level:
        return TIERS[limit], 0
    if level and late <= 1 and 0 < render < (23000, 24500, 26500)[level-1]:
        return (TIERS[level-1], 0) if stable else (active, 1)
    return active, 0


def analyze(lines, plan):
    messages = iter(line.split("[PresentLab] ", 1)[1].strip() for line in lines
                    if "[PresentLab] " in line and "automatic only, pad unavailable" not in line)
    def check(ok, reason):
        if not ok:
            raise ValueError(reason)

    for expected in ("build=51 HANGAR RT LSFG 4.0 Vulkan+AGC3 auto", "variant tiled=0 barriers=1",
                     "surface=14 route=14 distinct_devices=1", "route=14 input=import import_error_line=0",
                     "opening buffers=3 stride=10485760"):
        check(next(messages, "") == expected, "expected " + expected)
    check(next(messages, "").startswith("memory hangar="), "missing allocation")
    rows, signatures = [], {}
    active = resident = 2160
    stable = flips = 0
    for i, target in enumerate(PLANS[plan]):
        def read(name):
            fields = next(messages, "").split()
            check(fields and fields[0] == name, f"expected {name} at window {i}")
            data = {k: int(v, 16 if k.endswith("_sig") else 10)
                    for k, v in (field.split("=") for field in fields[1:])}
            check(data["phase"] == i and len(data) == len(fields)-1, f"bad record at {i}")
            return data

        extent, begin, profile = read("extent"), read("begin"), read("profile")
        latency, result, work = read("latency"), read("result"), read("work")
        allocation, auto = read("resident"), read("auto")
        count = 60 if active else 0
        resident = active or resident
        check((extent["height"], extent["width"], profile["flow"]) == (resident, resident*16//9, 33)
              and profile["bytes"] == allocation["graph"] > 0, f"graph at {i}")
        check(begin["pairs"] == 60 and begin["mode"] == result["mode"] == (2 if active else 0)
              and result["real"] == work["changed"] == 60 and result["hold"] == result["fallback"] == 0
              and result["mid"] == work["distinct"] == count and result["us"] > 0, f"cadence at {i}")
        for pct in (50, 95):
            stage = read("stages")
            check(stage["pct"] == pct and stage["n"] == count, f"stage samples at {i}")
        gpu, load = read("gpu"), read("load")
        check(gpu["valid"] == count and gpu["dispatches"] == 301*count
              and bool(gpu["ticks95"]) == bool(count), f"GPU samples at {i}")
        check(load["target"] == 1000*target and 0 <= load["real_late"] <= 60
              and 0 < work["render50"] <= work["render95"], f"load at {i}")
        check(work["real_sig"] == signatures.setdefault("source", work["real_sig"])
              and work["mid_sig"] == signatures.setdefault(active, work["mid_sig"]), f"signature at {i}")
        following, stable = decide(active, stable, work["render95"], load["real_late"])
        check((auto["active"], auto["next"], auto["stable"]) == (active, following, stable)
              and bool(auto["gap_us"]) == bool(i), f"decision at {i}")
        rows.append(dict(window=i, target_ms=target, **{k:v for k,v in auto.items() if k != "phase"},
                         render95_us=work["render95"], mid95_us=work["mid95"],
                         gpu95_us=gpu["ticks95"]/100, real95_us=latency["real95"],
                         real_late=load["real_late"], elapsed_us=result["us"],
                         real_fps=round(60e6/result["us"], 3),
                         output_fps=round((60+count)*1e6/result["us"], 3)))
        active = following
        flips += 61 + count
    end = re.fullmatch(r"handoff buffers=3 slots=(\d+)/(\d+)/(\d+)/0 retired=(\d+) blank=confirmed",
                       next(messages, ""))
    check(end and sum(map(int, end.groups()[:3])) == flips and int(end[4]) == flips-1, "handoff")
    check(next(messages, "") == "COMPLETE requesting shell exit" and next(messages, None) is None, "exit")
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", choices=PLANS)
    parser.add_argument("capture", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        rows = analyze(args.capture, args.plan)
    except (ValueError, KeyError) as exc:
        parser.error(str(exc))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
