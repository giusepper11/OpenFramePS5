"""Compare native Hangar runs, using phase p95 and elapsed-time weighted rates."""
import argparse
import csv
import re
import sys
from pathlib import Path

from analyze_lab52 import analyze, require


def summarize(plan, path):
    lines = path.read_text().splitlines()
    rows = analyze(lines, plan)
    lab = rows[0]["lab"]
    require(lab in (56, 57, 58, 59), "expected one native phase")
    work = next(line for line in lines if "[PresentLab] work phase=0 " in line)
    fields = dict(re.findall(r"(\w+)=(\w+)", work))
    total = lambda key: sum(row[key] for row in rows)
    real, generated, elapsed = total("real"), total("generated"), total("elapsed_us")
    return dict(plan=plan, lab=lab, real=real, generated=generated,
                real_fps=round(real * 1e6 / elapsed, 3),
                output_fps=round((real + generated) * 1e6 / elapsed, 3),
                late=total("real_late"), max_us=max(row["max_real_interval_us"] for row in rows),
                mid95_us=int(fields["mid95"]), real_sig=fields["real_sig"], mid_sig=fields["mid_sig"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="+", metavar="PLAN=LOG")
    args = parser.parse_args()
    results = []
    for item in args.captures:
        plan, sep, filename = item.partition("=")
        if not sep or plan not in ("normal", "ramp", "burst", "soak"):
            parser.error("expected normal, ramp, burst or soak followed by =LOG")
        try:
            results.append(summarize(plan, Path(filename)))
        except (ValueError, OSError) as error:
            parser.error(f"{filename}: {error}")
    writer = csv.DictWriter(sys.stdout, fieldnames=results[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(results)
