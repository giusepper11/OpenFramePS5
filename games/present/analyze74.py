"""Paired Flow 33 comparisons. Usage: python3 -B analyze74.py RUN_LOG"""
import json
import re
import sys
from pathlib import Path
from analyze73 import analyze, summarize


def compare(log):
    windows = re.split(r"build=74 window=(\d+) reference=(\d+) synthetic", log)
    if len(windows) != 13 or log.count("73 COMPLETE") != 1 or "73 FAIL" in log:
        raise ValueError("Expected four windows and a successful exit request")
    result = []
    for i in range(4):
        index, control, body = windows[1+3*i:4+3*i]
        if (int(index), int(control)) != (i, 1-i%2):
            raise ValueError("Unexpected window order")
        report = analyze("build=73 synthetic" + body + "\n73 COMPLETE")
        if i < 2:
            checks = re.findall(r"74 reference=(\d) scene=(\d) pairs=(\d+) mismatches=(\d+)", body)
            if checks != [(control,"0","120","0"), (control,"1","16","0")]:
                raise ValueError("Missing replay or different image fingerprints")
        result.append(report)

    return dict(timing(windows, result), matching_fingerprints=136)


def timing(windows, result):
    """Pool raw timestamps from two alternating pairs of Lab 73 windows."""
    def pooled(indices):
        rows = [tuple(map(int, row)) for i in indices for row in re.findall(
            r"73 pair=\d+ seed=\d+ real=(\d+) added=(\d+) gpu=(\d+) dt=(\d+),(\d+)", windows[3+3*i])]
        if len(rows)!=240 or any(min(row)<=0 for row in rows):
            raise ValueError("Missing timing samples")
        intervals = [v for row in rows for v in row[3:]]
        return dict(real_ns=summarize([row[0] for row in rows]),
                    added_ns=summarize([row[1] for row in rows]),
                    gpu_ns=summarize([row[2] for row in rows]),
                    flip_us=summarize(intervals), over_25ms=sum(x>25000 for x in intervals),
                    confirmed_fps=round(len(intervals)*1e6/sum(intervals),3),
                    peak_bytes=max(result[i]["bytes"]["peak"] for i in indices),
                    new_allocations=sum(result[i]["new_allocations"] for i in indices),
                    clock_fallbacks=sum(result[i]["host_clock_fallbacks"] for i in indices))

    control = pooled([0,2])
    candidate = pooled([1,3])
    return dict(reference=control, candidate=candidate,
                mean_change_pct=round(100*(candidate["gpu_ns"]["mean"]/control["gpu_ns"]["mean"]-1),3),
                window_means_ns=[r["generation_ns"]["mean"] for r in result],
                seeds_ns=[r["seed_ns"] for r in result])


if __name__ == "__main__":
    print(json.dumps(compare(Path(sys.argv[1]).read_text(encoding="utf-8-sig")), indent=2))
