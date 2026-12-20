"""Measure UHD midpoint RGB errors in 8-bit display levels.

Compare to native raster at the midpoint, which includes aliasing. The
endpoint-change mask also picks up temporal noise, especially on camera 1.
Pooling each image before differencing reduces sensitivity to fine texture.
All coordinates use the image's top left as the origin.
"""
import argparse
from pathlib import Path

import numpy as np

from compare_captures import read


def pool(image, size):
    h, w = image.shape[:2]
    return image.reshape(h // size, size, w // size, size, *image.shape[2:]).mean((1, 3))


def alignment(mid, ref):
    """Best integer offset of mid relative to ref in a +/-2 pixel search."""
    weights = np.array([.0722, .7152, .2126], dtype=np.float32)  # BGR
    a, b = mid @ weights, ref @ weights
    h, w = a.shape
    candidates = []
    for y in range(-2, 3):
        for x in range(-2, 3):
            delta = a[2+y:h-2+y, 2+x:w-2+x] - b[2:-2, 2:-2]
            candidates.append((np.abs(delta).mean(), x*x + y*y, x, y))
    return min(candidates)[2:]


def measure(prev, mid, following, ref):
    prev, mid, following, ref = (a.astype(np.float32, copy=False)
                                 for a in (prev, mid, following, ref))
    changed = np.max(np.abs(prev - following), axis=2) >= 16
    count = int(changed.sum())
    coarse = pool(ref, 4)
    sums, tiles = [], []
    for image in (prev, mid, following, (prev + following) * .5):
        error = np.abs(image - ref).mean(axis=2)
        sums.append((error.mean(dtype=np.float64),
                     error[changed].sum(dtype=np.float64),
                     np.abs(pool(image, 4) - coarse).mean(dtype=np.float64)))
        tiles.append(pool(error, 120))
    tile_errors = np.stack(tiles, axis=-1)
    y, x = np.unravel_index(tiles[1].argmax(), tiles[1].shape)
    return (np.array(sums).T, count, alignment(mid, ref),
            (int(x)*120, int(y)*120), tile_errors[y, x])


def report(label, scores, count, pixels):
    def values(row):
        return " ".join(f"{v:7.3f}" for v in row)
    masked = values(scores[1] / count) if count else "n/a"
    print(f"{label:>6} {values(scores[0])} | {100*count/pixels:6.2f}% {masked}"
          f" | {values(scores[2])}")


def clip_stats(frames):
    """Assess repeated frames and uneven image changes, independent of timing."""
    # Initial generated frame has no preceding real in the crop stream.
    real = frames[1::2, :, :, :3].astype(np.float32)
    generated = frames[2::2, :, :, :3].astype(np.float32)
    first = np.abs(real[:-1] - generated).mean(axis=(1, 2, 3))
    second = np.abs(generated - real[1:]).mean(axis=(1, 2, 3))
    repeats = int(np.count_nonzero((first == 0) | (second == 0)))
    return repeats, first.mean(), second.mean()


def check_clip(path, prev, mid, following):
    frames = np.fromfile(path, np.uint8).reshape(62, 360, 640, 4)
    for frame, source in zip(frames[-3:], (prev, mid, following)):
        if not np.array_equal(frame[:, :, :3], source[900:1260, 1600:2240]):
            raise ValueError(f"Clip tail differs from BMPs in {path}")
    repeats, first, second = clip_stats(frames)
    print(f"       center crop: {repeats}/30 exact endpoint repeats, "
          f"mean change prev->FG {first:.3f}, FG->next {second:.3f}")


def object_masks(prev, ref, empty_prev, empty_ref):
    """Use identical camera paths with no moving objects as controls.

    The midpoint mask compares two native raster images. The previous
    images are reconstructed, so require strong contrast to limit FSR
    history and edge contamination. Cleared pixels are a screen-space
    proxy, not a depth-reprojected disocclusion mask.
    """
    obj = np.any(ref != empty_ref, axis=2)
    if not np.any(obj) or obj.mean() > .5:
        raise ValueError("Missing object or mismatched native background")
    prior = np.max(np.abs(prev.astype(np.int16) - empty_prev), axis=2) >= 32
    return obj, prior & ~obj


def region_errors(mask, prev, mid, following, ref):
    """Return sample count and summed pixel MAE for pixel-weighted pooling."""
    p, m, n, r = (image[mask].astype(np.float32) for image in (prev, mid, following, ref))
    return np.array([len(p)] + [np.abs(x - r).sum(dtype=np.float64) / 3
                                for x in (p, m, n, (p + n) * .5)])


def report_regions(results):
    for label, row in zip(("object", "cleared"), results):
        count = int(row[0])
        values = " ".join(f"{v:7.3f}" for v in row[1:] / count) if count else "n/a"
        print(f"       {label:>7} {count:8d} px {values}")


def paired_errors(raw, mid, ref, masks):
    """Pool absolute RGB errors with exactly the same pixels for both passes."""
    a, b = (np.abs(x.astype(np.int16) - ref).sum(axis=2) for x in (raw, mid))
    return np.array([[a.size, a.sum(), b.sum()]] +
                    [[mask.sum(), a[mask].sum(), b[mask].sum()] for mask in masks])


def report_pairs(rows):
    for label, (count, raw, mid) in zip(("all", "object", "cleared"), rows):
        if count:
            print(f"       paired {label:>7} {count:8d} px raw {raw/(3*count):.4f}"
                  f" corrected {mid/(3*count):.4f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    control = parser.add_mutually_exclusive_group()
    control.add_argument("--static", type=Path, help="Build 8 native BMP directory")
    control.add_argument("--objects", type=Path,
                         help="Analyze sets 501-506 against build 9 BMPs in this directory")
    control.add_argument("--rotors", type=Path,
                         help="Compare sets 601-606 with untreated FG using build 9 backgrounds")
    control.add_argument("--layers", type=Path,
                         help="Compare sets 701-706 with layer correction off using build 9 backgrounds")
    control.add_argument("--recovery", type=Path,
                         help="Compare sets 811-816 with untreated FG using build 9 backgrounds")
    parser.add_argument("--previous", type=Path, help="Preceding build for matched comparisons")
    parser.add_argument("--freeze", type=Path, help="Build 11 controls to freeze exposed regions")
    args = parser.parse_args()
    if args.previous and not (args.layers or args.recovery):
        parser.error("--previous requires --layers or --recovery")
    if args.freeze and not args.previous:
        parser.error("--freeze requires --previous")
    backgrounds = args.recovery or args.layers or args.rotors or args.objects
    paired = np.zeros((3, 3), dtype=np.int64)
    builds = np.zeros_like(paired)
    pixels = 3840 * 2160
    total = np.zeros((3, 4))
    changed = 0
    print("RGB MAE order in every group: prev / FG / next / blend")
    print("   set       whole frame                 | endpoint change >=16 in any channel     | 4x4 block means")
    start = 811 if args.recovery else 701 if args.layers else 601 if args.rotors else 501 if args.objects else 401
    regions = np.zeros((2, 5))
    if backgrounds:
        print("Object = native change. Cleared = previous FSR change >=32, now native background.")
    for number in range(start, start + 6):
        def load(mode):
            return read(args.directory, number, mode, 3840, 2160)
        prev, mid, following, ref = map(load, ("prev", "mid", "next", "ref"))
        if args.static and not np.array_equal(ref, read(args.static, number - 100,
                                                        "native", 3840, 2160)):
            raise ValueError(f"Reference pose differs from build 8 for {number}")
        scores, count, shift, xy, errors = measure(prev, mid, following, ref)
        report(str(number), scores, count, pixels)
        print(f"       best FG offset {shift}, worst FG tile 120x120 at {xy}, MAE",
              " ".join(f"{v:.3f}" for v in errors))
        if np.array_equal(mid, prev) or np.array_equal(mid, following):
            print("       FG matches an endpoint exactly")
        if backgrounds:
            old_prev, old_ref = (read(backgrounds, 401+number-start, suffix, 3840, 2160)
                                 for suffix in ("prev", "ref"))
            masks = object_masks(prev, ref, old_prev, old_ref)
            result = np.array([region_errors(mask, prev, mid, following, ref) for mask in masks])
            report_regions(result)
            regions += result
            if args.rotors or args.layers or args.recovery:
                pair = paired_errors(load("raw"), mid, ref, masks)
                report_pairs(pair)
                paired += pair
            if args.previous:
                def earlier(mode):
                    return read(args.previous, (701 if args.recovery else 601)+number-start,
                                mode, 3840, 2160)
                if not np.array_equal(earlier("ref"), ref):
                    raise ValueError(f"Previous reference differs for {number}")
                baseline = earlier("prev")
                if args.freeze:
                    index = 601+number-start
                    if not np.array_equal(read(args.freeze, index, "ref", 3840, 2160), ref):
                        raise ValueError(f"Frozen reference differs for {number}")
                    baseline = read(args.freeze, index, "prev", 3840, 2160)
                frozen = object_masks(baseline, ref, old_prev, old_ref)
                change = paired_errors(earlier("mid"), mid, ref, frozen)
                print("Fixed exposed MAE previous/current", change[2, 1:]/(3*change[2, 0])
                      if change[2, 0] else "n/a")
                builds += change
        clip = args.directory / f"OpenFrame-Sponza-{number}.bgra"
        if clip.exists():
            check_clip(clip, prev, mid, following)
        if number != 401:  # Static control excluded from movement statistics.
            total += scores
            changed += count
    views = 6 if backgrounds else 5
    total[[0, 2]] /= views
    report("moving", total, changed, pixels * views)
    if backgrounds:
        report_regions(regions)
    if args.rotors or args.layers or args.recovery:
        report_pairs(paired)
    if args.previous:
        print("Fixed regions: raw = previous build, corrected = current build")
        report_pairs(builds)


if __name__ == "__main__":
    main()
