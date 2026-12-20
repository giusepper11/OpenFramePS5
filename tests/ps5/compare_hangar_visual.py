"""Compare matched PS5 replay folders from hangar_visual.py. Requires NumPy and Pillow."""
from pathlib import Path
import argparse
import json

import numpy as np
from PIL import Image


def read(folder, name, shape):
    with Image.open(folder / (name + ".png")) as im:
        if im.size != shape or im.mode != "RGB":
            raise ValueError(f"Unexpected capture {im.filename}")
        return np.asarray(im, dtype=np.int16)


def motion(folder, region):
    # Mean RGB code, not linear luminance. Every even index is an interpolated frame.
    a = np.stack([read(folder, f"r{region}-{i}", (512, 320)).mean(axis=2)
                  for i in range(34)])
    delta = np.abs(np.diff(a, axis=0))
    gradient = sum(np.abs(np.diff(a, axis=axis)).mean(axis=(1, 2)) for axis in (1, 2))
    mid = gradient[::2].mean()
    real = gradient[1::2].mean()
    # Fixed screen coordinates. Motion and newly revealed geometry contribute too.
    left, center, right = a[1:-1:2], a[2::2], a[3::2]
    excursion = np.maximum(np.minimum(left, right) - center, center - np.maximum(left, right))
    return dict(region=region, mean_step=delta.mean(), real_gradient=real, mid_gradient=mid,
                gradient_gap=abs(real-mid), outside_endpoints_gt8_pct=100*(excursion > 8).mean())


def compare(full, old, new):
    report = {"motion": {}, "vs_full": []}
    for name, folder in (("full", full), ("compact", old), ("stable", new)):
        report["motion"][name] = [motion(folder, k) for k in range(4)]
    for mode in range(4):
        for kind in ("real", "mid"):
            key = f"{mode}-{kind}"
            base = read(full, key, (3840, 2160))
            row = dict(mode=mode, kind=kind)
            for name, folder in (("compact", old), ("stable", new)):
                error = np.abs(base-read(folder, key, (3840, 2160)))
                row[name] = dict(mae=error.mean(), gt8_pct=100*(error.max(axis=2) > 8).mean())
            report["vs_full"].append(row)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for param in ("full", "old", "new"):
        parser.add_argument(param, type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(args.full, args.old, args.new), indent=2))
