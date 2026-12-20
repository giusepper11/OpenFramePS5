"""Compare two matched PS5 capture runs against unfiltered native raster."""
import argparse
from pathlib import Path
import struct

import numpy as np


def read(directory, number, mode, width=1920, height=1080):
    path = directory / f"OpenFrame-Sponza-{number:03d}-{mode}.bmp"
    data = path.read_bytes()
    size = 54 + width * height * 4
    if len(data) != size or struct.unpack_from("<2sIIIIiiHHI", data) != (
            b"BM", size, 0, 54, 40, width, -height, 1, 32, 0):
        raise ValueError(f"Unexpected capture format in {path}")
    return np.frombuffer(data, np.uint8, offset=54).reshape(height, width, 4)[:, :, :3]


def uhd(directory):
    rows = []
    print("Camera   1080p     FSR  RCAS50")
    for camera in range(1, 7):
        def load(mode):
            return read(directory, 300 + camera, mode, 3840, 2160)

        raster = load("1080p")
        if not (np.array_equal(raster[::2], raster[1::2]) and
                np.array_equal(raster[:, ::2], raster[:, 1::2])):
            raise ValueError(f"Camera {camera} failed nearest expansion")
        ref = load("native").astype(np.float32)
        plain, sharp = load("fsr-rcas0"), load("fsr-rcas50")
        if np.array_equal(plain, sharp) or np.array_equal(plain, raster):
            raise ValueError(f"Camera {camera} has duplicate modes")
        row = [np.abs(image - ref).mean(dtype=np.float64)
               for image in (raster, plain, sharp)]
        rows.append(row)
        print(f"{camera:6d}", *(f"{value:7.3f}" for value in row))
    print("   MAE", *(f"{value:7.3f}" for value in np.mean(rows, axis=0)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path, nargs="?")
    parser.add_argument("--uhd", action="store_true", help="Check one build 8 directory")
    args = parser.parse_args()
    if args.uhd and args.after is None:
        return uhd(args.before)
    if args.uhd or args.after is None:
        parser.error("Supply --uhd DIRECTORY or BEFORE AFTER")
    rows = []
    print("Camera    540p   FSR old/new   RCAS50 old/new")
    for camera in range(1, 7):
        def old(mode):
            return read(args.before, 100 + camera, mode)

        def new(mode):
            return read(args.after, 200 + camera, mode)

        for control in ("540p", "native"):
            if not np.array_equal(old(control), new(control)):
                raise ValueError(f"Camera {camera} changed {control} control")
        ref = new("native").astype(np.float32)
        images = [new("540p"), old("fsr-rcas0"), new("fsr-rcas0"),
                  old("fsr-rcas50"), new("fsr-rcas50")]
        row = [np.abs(image - ref).mean(dtype=np.float64) for image in images]
        rows.append(row)
        print(f"{camera:6d}", *(f"{value:7.3f}" for value in row))
    print("   MAE", *(f"{value:7.3f}" for value in np.mean(rows, axis=0)))


if __name__ == "__main__":
    main()
