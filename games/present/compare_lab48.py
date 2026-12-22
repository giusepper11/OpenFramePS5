"""Compare complete SDR Lab 15 quality captures from Vulkan and scheduled linear AGC V3."""
import argparse
import csv
from decimal import Decimal
import sys

from analyze_lab9 import analyze


REFERENCE_FIELDS = (
    "phase", "flow", "step", "frames", "pairs", "repeat", "lighting", "delay",
    "samples", "real_sig", "ref_sig", "blend", "edges", "moving", "reflected", "temporal",
)
QUALITY_FIELDS = (
    "mae", "psnr_db", "large_pct", "gradient_mae", "loss_pct", "echo_pct",
    "reflection_mae", "variation_mae",
)
RAW_FIELDS = ("error", "squared", "large", "gradient", "loss", "echo", "reflection", "variation")


def compare(control, candidate):
    _, vulkan = analyze(control, version=15)
    _, native = analyze(candidate, version=15)
    if vulkan[0].get("native_agc") or vulkan[0].get("synthetic_fp16") or native[0].get("native_agc") != 3:
        raise ValueError("expected SDR Vulkan followed by scheduled linear AGC V3")
    rows = []
    for vk, agc in zip(vulkan, native, strict=True):
        for key in REFERENCE_FIELDS:
            if vk[key] != agc[key]:
                raise ValueError(f"reference mismatch in phase {vk['phase']}: {key}")
        row = {key: vk[key] for key in REFERENCE_FIELDS}
        row["blend_mae"] = vk["blend_mae"]
        row["mid_sig_match"] = int(vk["mid_sig"] == agc["mid_sig"])
        for label, run in (("vk", vk), ("agc3", agc)):
            for key in (*RAW_FIELDS, *QUALITY_FIELDS, "mid_sig"):
                row[f"{label}_{key}"] = run[key]
        for key in QUALITY_FIELDS:
            row[f"{key}_delta"] = f'{Decimal(agc[key]) - Decimal(vk[key]):.4f}'
        rows.append(row)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vulkan", type=argparse.FileType("r"))
    parser.add_argument("agc3", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        rows = compare(args.vulkan, args.agc3)
    except ValueError as error:
        parser.error(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
