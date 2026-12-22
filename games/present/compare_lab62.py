"""Compare three consecutive Hangar stress cycles per controller and one Lab61 normal run."""
import argparse
import csv
import sys
from pathlib import Path

from analyze_lab52 import PLANS, SOAK_COMPARISON_LABS, analyze_capture, require


def summarize(lines, plan, expected_lab):
    rows, summaries = analyze_capture(lines, plan)
    require(len(summaries) == 1 and rows[0]["lab"] == expected_lab,
            f"expected standalone Lab{expected_lab}")
    cycle_windows = len(PLANS["burst"] if plan == "soak" else PLANS[plan])
    for offset in range(0, len(rows), cycle_windows):
        windows = rows[offset:offset + cycle_windows]
        real = sum(row["real"] for row in windows)
        generated = sum(row["generated"] for row in windows)
        elapsed = sum(row["elapsed_us"] for row in windows)
        yield {
            "plan": plan,
            "lab": expected_lab,
            "cycle": offset // cycle_windows + 1,
            "real": real,
            "generated": generated,
            "elapsed_us": elapsed,
            "real_late": sum(row["real_late"] for row in windows),
            "real_fps": f"{real * 1e6 / elapsed:.3f}",
            "output_fps": f"{(real + generated) * 1e6 / elapsed:.3f}",
            "max_real_interval_us": max(row["max_real_interval_us"] for row in windows),
            **{f"phase_{key}": value for key, value in summaries[0].items()},
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for lab in SOAK_COMPARISON_LABS:
        parser.add_argument(f"lab{lab}", metavar=f"LAB{lab}_SOAK", type=Path)
    parser.add_argument("--normal", required=True, type=Path, metavar="LAB61_NORMAL")
    args = parser.parse_args()
    captures = [(getattr(args, f"lab{lab}"), "soak", lab) for lab in SOAK_COMPARISON_LABS]
    captures.append((args.normal, "normal", 61))
    results = []
    for path, plan, lab in captures:
        try:
            with path.open() as capture:
                results.extend(summarize(capture, plan, lab))
        except (OSError, ValueError) as error:
            parser.error(f"{path}: {error}")
    writer = csv.DictWriter(sys.stdout, fieldnames=results[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(results)


if __name__ == "__main__":
    main()
