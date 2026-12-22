"""Summarize paired console captures for the UHD HDR diagnostic."""
import csv
from pathlib import Path
import re
import sys


def parse_lines(path, lines):

    def one(prefix):
        matches = [line for line in lines if line.startswith(prefix)]
        if len(matches) != 1:
            raise ValueError(f"{path}: expected one {prefix} line")
        return matches[0]

    def numbers(prefix):
        return {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", one(prefix))}

    header = one("build=")
    build = numbers("build=")["build"]
    backend = {63: "Vulkan", 64: "AGC", 65: "AGC", 67: "AGC"}[build]
    if header != f"build={build} {backend} LSFG4 Flow33 X2 3840x2160 PQ BT2020 synthetic_scene=1":
        raise ValueError(f"{path}: unexpected workload")
    one("blank=confirmed released=1")
    one("COMPLETE requesting shell exit")
    stages = [line for line in lines if line.startswith("status ")]
    if stages != [f"status stage={stage} rc=0 resolution=2 dynamic_range=2"
                  for stage in ("open", "registered", "real", "mid", "real", "mid")]:
        raise ValueError(f"{path}: invalid HDR status")
    m = numbers("bytes ")
    peak = m["vk_peak" if build == 63 else "agc_peak"]
    if peak != m["graph"] + m["history"] + m["auxiliary"] or peak + m["video"] != m["tracked_peak"]:
        raise ValueError(f"{path}: allocation totals disagree")
    t = numbers("pairs=")
    if (t["pairs"], t["intervals"], t["distinct"], t["fallback"]) != (120, 239, 120, 0):
        raise ValueError(f"{path}: incomplete or unreliable sample")
    row = dict(backend=backend, graph=m["graph"], history=m["history"], auxiliary=m["auxiliary"],
               video=m["video"], tracked_peak=m["tracked_peak"],
               flips_s=round(239e6 / t["duration_us"], 4), late=t["late"],
               mean_us=t["mid_mean_us"], p95_us=numbers("mid_p95_us=")["mid_p95_us"],
               max_us=t["mid_max_us"])
    for pair in (0, 119):
        for mid in (0, 1):
            line = one(f"pair={pair} mid={mid} ")
            row[f"{'mid' if mid else 'real'}_{pair}"] = line.split("signature=")[1].split()[0]
    if build == 65:
        if m["history"] or m["tracked_peak"] > 256 * 1024**2:
            raise ValueError(f"{path}: compact memory budget exceeded")
        row["backend"] = "AGC compact"
    if build == 67:
        owned = numbers("runtime=")
        if (owned["runtime"] != owned["fixed"] + owned["work"] + owned["commands"]
                or owned["runtime"] + owned["renderer"] + owned["endpoints"] != peak
                or owned["nonvideo"] != peak or owned["reopened"] != 1
                or owned["endpoints"] != m["history"] or peak >= 192 * 1024**2):
            raise ValueError(f"{path}: invalid zero-copy allocation report")
        row["backend"] = "AGC runtime"
    if any(line.startswith("stress ") for line in lines):
        row["passes"] = numbers("stress ")["source_passes"]
        row.update(numbers("source_mean_us="))
    return row


def captures(path):
    text = Path(path).read_text(encoding="utf-8", errors="replace")
    lines = [line.split("[PresentLab] ", 1)[1] for line in text.splitlines()
             if "[PresentLab] " in line]
    markers = [i for i, line in enumerate(lines) if line.startswith("stress ")]
    if any(line.startswith("build=67 ") for line in lines):
        phases = len(markers) or 1
        if lines.count(f"runtime_pairs={120*phases} seeds={phases} released=1") != 1:
            raise ValueError(f"{path}: incomplete runtime lifecycle")
    if not markers:
        return [parse_lines(path, lines)]
    if [lines[i] for i in markers] != [f"stress phase={i} source_passes={n}"
                                       for i, n in enumerate((1, 4, 8))]:
        raise ValueError(f"{path}: invalid stress sequence")
    blank = lines.index("blank=confirmed released=1")
    return [parse_lines(path, lines[:markers[0]] + lines[start:end] + lines[blank:])
            for start, end in zip(markers, markers[1:] + [blank])]


def parse(path):
    rows = captures(path)
    if len(rows) != 1:
        raise ValueError("Expected one phase")
    return rows[0]


if __name__ == "__main__":
    rows = [row for p in sys.argv[1:] for row in captures(p)]
    if len({row["backend"] for row in rows}) < 2 or len({"passes" in row for row in rows}) != 1:
        sys.exit("Supply at least two different backends in the same measurement mode")
    writer = csv.DictWriter(sys.stdout, fieldnames=list(rows[0]))
    writer.writeheader()
    writer.writerows(rows)
