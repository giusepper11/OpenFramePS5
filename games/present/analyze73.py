"""Check one complete Present Lab 73 window. Times are GPU ns and flip us."""
import argparse
import json
from pathlib import Path
import re
from statistics import mean


def summarize(values):
    n = len(values)
    if not n:
        return None
    return dict(samples=n, mean=round(mean(values), 3),
                p95=sorted(values)[(95*n+99)//100-1], maximum=max(values))


def analyze(log):
    if log.count("build=73 synthetic") != 1 or "73 COMPLETE" not in log or "73 FAIL" in log:
        raise ValueError("Need one complete successful run")
    memory = re.search(r"73 fixed=(\d+) work=(\d+) commands=(\d+) display=(\d+) peak=(\d+)", log)
    summary = re.search(r"73 generated=(\d+) displayed_mid=(\d+) real=(\d+) fallback_clock=(\d+) "
                        r"bypass=(\d+) allocations=(\d+) new=(\d+)", log)
    if not memory or not summary:
        raise ValueError("Missing counters")
    fixed, work, commands, display, peak = map(int, memory.groups())
    if fixed+work+commands+display != peak:
        raise ValueError("Inconsistent memory accounting")
    generated, shown, real, fallback, bypass, allocations, new = map(int, summary.groups())
    rows = [tuple(map(int, row)) for row in re.findall(
        r"73 pair=(\d+) seed=(\d+) real=(\d+) added=(\d+) gpu=(\d+) dt=(\d+),(\d+) "
        r"edge=(\d+) hud=(\d+) dark=(\d+)", log)]
    if [row[0] for row in rows] != list(range(120)) or (generated, shown, real, bypass) != (120,120,121,1):
        raise ValueError("Missing or reordered confirmations")
    if any(not a or not b or (r+g and r+g != t) or (i and seed)
           for i,seed,r,g,t,a,b,*_ in rows):
        raise ValueError("Invalid timing")
    dt = [v for row in rows for v in row[5:7]]
    duration = sum(dt)/1e6
    gpu = summarize([row[4] for row in rows if row[4]])
    return dict(scene="synthetic SDR ramp, HUD and moving strip", build=73,
                duration_s=duration, source_fps=round(generated/duration, 3),
                confirmed_fps=round(len(dt)/duration, 3), generated=generated,
                displayed_midpoints=shown, confirmed_real=real, host_clock_fallbacks=fallback,
                intervals_us=summarize(dt), intervals_over_25ms=sum(v>25000 for v in dt),
                seed_ns=rows[0][1], generation_ns=gpu,
                real_ns=summarize([row[2] for row in rows if row[2]]),
                added_ns=summarize([row[3] for row in rows if row[3]]),
                under_4ms=bool(gpu and gpu["samples"]==120 and gpu["mean"]<4000000),
                bytes=dict(fixed=fixed, work=work, commands=commands, display=display, peak=peak),
                within_64MiB=peak<=64*1024*1024, allocations=allocations, new_allocations=new,
                bypasses=bypass, edge=summarize([row[7] for row in rows]),
                hud_abs_error=summarize([abs(row[8]-255) for row in rows]),
                dark_abs_error=summarize([abs(row[9]-4) for row in rows]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    print(json.dumps(analyze(args.log.read_text(encoding="utf-8-sig")), indent=2))
