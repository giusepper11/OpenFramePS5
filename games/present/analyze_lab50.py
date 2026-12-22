"""Combine the Lab 50 graph resolution timing and quality captures."""
import argparse
import csv
from decimal import Decimal
import sys

from analyze_lab9 import GRAPH50_HEIGHTS, analyze, require
from compare_lab48 import QUALITY_FIELDS, RAW_FIELDS


BASELINE_FIELDS = (
    "mode", "flow", "step", "frames", "pairs", "repeat", "lighting", "delay",
    "samples", "real_sig", "ref_sig", "blend", "edges", "moving", "reflected", "temporal",
)
TIMING_FIELDS = (
    "pairs", "render50", "render95", "mid95", "age95", "real50", "real95", "real99",
    "first95", "late", "dt95", "dt99", "fps", "source_fps", "real_sig", "mid_sig",
    "gpu50_us", "gpu95_us", "residual_mean_us", "dispatches", "barriers", "flushes", "words",
)


def compare(timing, quality, agc48):
    _, time_rows = analyze(timing, version=50)
    _, quality_rows = analyze(quality, version=50)
    _, control_rows = analyze(agc48, version=15)
    require("step" not in time_rows[0] and "step" in quality_rows[0], "expected Lab 50 timing then quality")
    require(control_rows[0].get("native_agc") == 3, "expected scheduled linear Lab 48 control")
    control = {row["step"]: row for row in control_rows if row["flow"] == 33}
    results = []
    for q in quality_rows:
        height, step = q["graph_height"], q["step"]
        base = control[step]
        for key in BASELINE_FIELDS:
            require(q[key] == base[key], f"Lab 48 Flow 33 reference mismatch at {height}p step {step}: {key}")
        mid_match = int(q["mid_sig"] == base["mid_sig"])
        if height == GRAPH50_HEIGHTS[0]:
            require(mid_match, f"4K midpoint signature mismatch against Lab 48 at step {step}")
            for key in RAW_FIELDS:
                require(q[key] == base[key], f"4K metric mismatch against Lab 48 at step {step}: {key}")
        index = GRAPH50_HEIGHTS.index(height) * 2
        warm, t = time_rows[index:index+2]
        require(q["graph"] == t["graph"] and q["hangar"] == t["hangar"],
                f"timing and quality allocation mismatch at {height}p")
        row = {
            "graph_width": q["graph_width"], "graph_height": height, "flow": q["flow"], "step": step,
            "graph_bytes": q["graph"], "graph_mib": f'{q["graph"]/2**20:.3f}',
            "warmup_mid95_us": warm["mid95"], "warmup_gpu95_us": warm["gpu95_us"],
            "quality_pairs": q["pairs"], "quality_samples": q["samples"], "quality_ref_sig": q["ref_sig"],
            "quality_real_sig": q["real_sig"], "quality_mid_sig": q["mid_sig"],
            "agc48_mid_sig_match": mid_match, "quality_blend_mae": q["blend_mae"],
        }
        for key in TIMING_FIELDS:
            row[f"timing_{key}"] = t[key]
        for key in ("prep", "input", "record", "cache", "send", "wait", "finish", "output", "flip"):
            for pct in (50, 95):
                column = f"{key}{pct}"
                row[f"timing_{column}_us"] = t[column]
        for key in RAW_FIELDS:
            row[f"quality_{key}"] = q[key]
        for key in QUALITY_FIELDS:
            row[f"quality_{key}"] = q[key]
            row[f"delta_4k_{key}"] = f'{Decimal(q[key]) - Decimal(base[key]):.4f}'
        results.append(row)
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("timing", type=argparse.FileType("r"))
    parser.add_argument("quality", type=argparse.FileType("r"))
    parser.add_argument("agc48", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        rows = compare(args.timing, args.quality, args.agc48)
    except ValueError as error:
        parser.error(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
