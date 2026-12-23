"""Analyze one 1080p SDR Flow 33/50 comparison. Optional lossless RGB crops."""
import argparse
import json
import math
import re
from pathlib import Path
from analyze73 import analyze
from analyze74 import timing


def quality(rows):
    # Sixteen staggered 4x4 grids total one full frame of samples per speed.
    sites = 1920*1080
    absolute, squared, hud, motion, large = map(sum, zip(*rows))
    return dict(rgb_mae=absolute/(3*sites),
                psnr_db=10*math.log10(255**2*3*sites/squared) if squared else None,
                hud_region_mae=hud/(3*672*56), motion_region_mae=motion/(3*1088*440),
                large_pct=100*large/sites)


def compare(log):
    windows = re.split(r"build=75 window=(\d+) flow=(\d+) synthetic", log)
    if len(windows)!=13 or log.count("73 COMPLETE")!=1 or "73 FAIL" in log:
        raise ValueError("Need a single completed run")
    reports, errors = [], {}
    for i, flow in enumerate((33,50,33,50)):
        index, actual, body = windows[1+3*i:4+3*i]
        if (int(index),int(actual)) != (i,flow):
            raise ValueError("Unexpected flow or window order")
        reports.append(analyze("build=73 synthetic" + body + "\n73 COMPLETE"))
        rows = [tuple(map(int, row)) for row in re.findall(
            r"75 flow=(\d+) speed=(\d+) pair=(\d+) abs=(\d+) sq=(\d+) hud=(\d+) motion=(\d+) large=(\d+)", body)]
        expected = [(flow,s,p) for s in (12,36) for p in range(1,17)] if i<2 else []
        if [row[:3] for row in rows]!=expected:
            raise ValueError("Incomplete quality replay")
        if i<2:
            errors[flow] = {speed:quality([row[3:] for row in rows if row[1]==speed])
                            for speed in (12,36)}
    result = timing(windows,reports)
    for flow,key in ((33,"reference"),(50,"candidate")):
        item = result.pop(key)
        item["under_4ms"] = item["gpu_ns"]["mean"] < 4000000
        item["quality"] = errors[flow]
        result[f"flow{flow}"] = item
    return result


def crops(log):
    chunks = re.findall(r"75 crop=(\d+) row=(\d+) part=(\d+) ([a-f0-9]+)", log)
    expected = [(f,y,x) for f in (0,33,50) for y in range(64) for x in range(3)]
    if [tuple(map(int,c[:3])) for c in chunks]!=expected or any(len(c[3])!=192 for c in chunks):
        raise ValueError("Missing, malformed or duplicate crop data")
    return {f:bytes.fromhex("".join(c[3] for c in chunks if int(c[0])==f)) for f in (0,33,50)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--crops", type=Path)
    args = parser.parse_args()
    log = args.log.read_text(encoding="utf-8-sig")
    print(json.dumps(compare(log), indent=2))
    if args.crops:
        images = crops(log)
        args.crops.mkdir()
        for flow, data in images.items():
            name = f"flow{flow}" if flow else "reference"
            (args.crops / f"{name}.ppm").write_bytes(b"P6\n96 64\n255\n"+data)
