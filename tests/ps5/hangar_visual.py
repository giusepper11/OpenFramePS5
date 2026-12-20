"""Decode SP_HANGAR_VISUAL output into lossless UHD images and frame crops."""
from pathlib import Path
import argparse
from PIL import Image

REGIONS = [(2820, 600), (1360, 940), (1312, 1640), (2112, 1520)]


def extract(source, dest):
    dest.mkdir(parents=True, exist_ok=True)

    def frame(name, width=3840, height=2160):
        raw = stream.read(width * height * 4)
        if len(raw) != width * height * 4:
            raise ValueError("Incomplete capture at " + name)
        image = Image.frombytes("RGB", (width, height), raw, "raw", "BGRX")
        image.save(dest / (name + ".png"), compress_level=2)
        return image

    with source.open("rb") as stream:
        for mode in range(4):
            if mode == 3:
                last = {}
                for i in range(34):
                    for k in range(len(REGIONS)):
                        last[i % 2, k] = frame(f"r{k}-{i}", 512, 320)
            for phase, kind in enumerate(("mid", "real")):
                image = frame(f"{mode}-{kind}")
                if mode == 3:
                    for k, (x, y) in enumerate(REGIONS):
                        crop = image.crop((x, y, x+512, y+320))
                        if crop.tobytes() != last[phase, k].tobytes():
                            raise ValueError("Mismatched final pair")
        if stream.read(1):
            raise ValueError("Unexpected trailing data")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    extract(args.source, args.dest)
