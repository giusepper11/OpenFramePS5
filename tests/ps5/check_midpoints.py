"""Verify matched unguarded and guarded SDR sequences. Requires NumPy."""
import argparse
import json
from pathlib import Path

import numpy as np


def check(previous, midpoint, current, guarded):
    # The shader operates before rounding to 8-bit. A decoded reference
    # therefore allows one code of uncertainty at fractional boundaries.
    lo = np.minimum(previous, current) - 2
    hi = np.maximum(previous, current) + 2
    delta = np.clip(np.clip(midpoint, lo, hi) - midpoint, -12, 12)
    actual = guarded - midpoint
    error = np.abs(actual - 0.75 * delta)
    # Halfway ties at opposite parity can round a 9.0 step to 10.
    if error.max() > 1.0 or np.abs(actual).max() > 10:
        raise ValueError(f"Incorrect correction: error={error.max()}, peak={np.abs(actual).max()}")
    return int(np.count_nonzero(actual))


def host(a, b):
    def frames(path):
        return np.memmap(path, dtype=np.uint8, mode="r").reshape(3, 2160, 3840, 4)
    before, after = frames(a), frames(b)
    if not np.array_equal(before[:2], after[:2]):
        raise ValueError("Real frames changed")
    changed = 0
    for y in range(0, 2160, 120):
        def rgb(frame):
            return frame[y:y+120, :, :3].astype(np.int16)
        changed += check(rgb(before[0]), rgb(before[2]), rgb(before[1]), rgb(after[2]))
    return dict(real_frames=2, midpoints=1, changed_channels=changed)


def replay(a, b):
    from compare_hangar_visual import read
    changed = 0
    for mode in range(4):
        name = f"{mode}-real"
        if not np.array_equal(read(a, name, (3840, 2160)), read(b, name, (3840, 2160))):
            raise ValueError(f"Real UHD output changed in mode {mode}")
    for region in range(4):
        for i in range(1, 34):
            name = f"r{region}-{i}"
            old, new = (read(folder, name, (512, 320)) for folder in (a, b))
            if i % 2:
                if not np.array_equal(old, new):
                    raise ValueError(f"Real crop changed at {name}")
                if i > 1:
                    changed += check(previous, mid, old, guarded)
                previous = old
            else:
                mid, guarded = old, new
    # Frame 0 has no captured predecessor in each crop.
    return dict(real_frames=4, real_crops=68, midpoint_crops=64, changed_channels=changed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", action="store_true", help="Compare raw host pair.bgra files")
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    report = (host if args.host else replay)(args.before, args.after)
    if not report["changed_channels"]:
        raise ValueError("No midpoint correction observed")
    print(json.dumps(report))
