"""Compare rendered-reference quality on hybrid and native Flow 33 presenters."""
import argparse
import csv
from decimal import Decimal
import sys

from analyze_lab9 import analyze, require
from analyze_lab50 import BASELINE_FIELDS
from compare_lab48 import QUALITY_FIELDS


def compare(hybrid, native):
    _, control = analyze(hybrid, version=50)
    _, candidate = analyze(native, version=55)
    rows = []
    for a, b in zip(control, candidate, strict=True):
        require("step" in a, "expected a Lab 50 quality capture")
        for key in (*BASELINE_FIELDS, "graph_width", "graph_height"):
            require(a[key] == b[key], f"reference mismatch at phase {a['phase']} for {key}")
        row = {key: a[key] for key in ("phase", "graph_height", "step", "samples", "ref_sig")}
        row["mid_sig_match"] = int(a["mid_sig"] == b["mid_sig"])
        for key in QUALITY_FIELDS:
            row["hybrid_" + key] = a[key]
            row["native_" + key] = b[key]
            row["delta_" + key] = Decimal(b[key]) - Decimal(a[key])
        rows.append(row)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hybrid", type=argparse.FileType("r"))
    parser.add_argument("native", type=argparse.FileType("r"))
    args = parser.parse_args()
    try:
        result = compare(args.hybrid, args.native)
    except ValueError as error:
        parser.error(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=result[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(result)
