"""Compare complete SDR Hangar Lab 14 captures. Times include API transitions."""
import argparse
import csv
import sys
from analyze_lab9 import analyze


def compare(baseline, hybrid):
    _, vk = analyze(baseline, version=14)
    _, agc = analyze(hybrid, version=14)
    base, candidate = vk[0].get("native_agc", 0), agc[0].get("native_agc", 0)
    if "synthetic_fp16" in vk[0] or base > candidate or (base == candidate and base != 3):
        raise ValueError("expected SDR Vulkan or an earlier AGC build followed by an AGC candidate")
    if base == candidate == 3:
        if sum(vk[0][k] != agc[0][k] for k in ("tiled", "scheduled")) != 1:
            raise ValueError("vary exactly one V3 setting")
    left = ("vk", "agc1", "agc2", "control")[base]
    right = ("", "agc", "agc2", "agc3")[candidate]
    keys = ("phase", "flow", "pairs", "repeat", "lighting", "delay", "real_sig")
    rows = []
    for a, b in zip(vk, agc, strict=True):
        if any(a[k] != b[k] for k in keys):
            raise ValueError(f"source or schedule mismatch at phase {a['phase']}")
        row = {k: a[k] for k in keys}
        for name, run in ((left, a), (right, b)):
            for field in ("mid95", "render95", "real95", "fps", "late", "hold", "blocked",
                          "fallback", "graph", "mid_sig"):
                row[f"{name}_{field}"] = run[field]
            if run.get("native_agc") == 3:
                for field in ("tiled", "scheduled", "gpu50_us", "gpu95_us", "residual_mean_us",
                              "dispatches", "barriers", "flushes", "words"):
                    row[f"{name}_{field}"] = run[field]
        row["mid_match"] = int(a["mid_sig"] == b["mid_sig"])
        row["mid95_delta_us"] = b["mid95"] - a["mid95"]
        row["mid95_delta_pct"] = f'{100 * row["mid95_delta_us"] / a["mid95"]:.2f}'
        rows.append(row)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vulkan", type=argparse.FileType("r"))
    parser.add_argument("hybrid", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        result = compare(args.vulkan, args.hybrid)
    except ValueError as error:
        parser.error(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=result[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(result)
