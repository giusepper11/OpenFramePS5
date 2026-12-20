"""Compare matched Hangar motion crops decoded by hangar_visual.py.

Mean absolute frame change divided by mean spatial gradient compensates
for uniform contrast changes. Motion, occlusions and aliasing still affect
this screen-space ratio. Inspect the crops before attributing it to flicker.
"""
import argparse
import json
from pathlib import Path

from compare_hangar_visual import motion


def measure(folder, region):
    stats = motion(folder, region)
    detail = (stats["real_gradient"] + stats["mid_gradient"]) / 2
    if detail <= 0:
        raise ValueError(f"No spatial detail in {folder}, region {region}")
    return dict(stats, detail=detail, step_per_detail=stats["mean_step"] / detail)


def compare(before, after):
    rows = []
    for region, name in enumerate(("wing", "silhouette", "reflection", "shadow")):
        a = measure(before, region)
        b = measure(after, region)
        rows.append(dict(
            name=name, before=a, after=b,
            detail_gain_pct=100 * (b["detail"] / a["detail"] - 1),
            step_per_detail_delta=b["step_per_detail"] - a["step_per_detail"],
            gradient_gap_delta=b["gradient_gap"] - a["gradient_gap"],
            excursion_delta_pp=b["outside_endpoints_gt8_pct"] - a["outside_endpoints_gt8_pct"],
        ))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(args.before, args.after), indent=2, allow_nan=False))
