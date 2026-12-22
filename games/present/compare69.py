"""Check one matched pair of Lab 68/69 PS5 captures and print measured deltas."""
import re
from pathlib import Path
from sys import argv


def read(path, build):
    text = Path(path).read_text(encoding="utf-8-sig")
    lines = [line.split("[PresentLab] ", 1)[1] for line in text.splitlines()
             if "[PresentLab] " in line]
    log = "\n".join(lines)
    fields = dict(re.findall(r"(\w+)=([\w.]+)", log))
    expected = dict(build=build, pairs=120, intervals=239, runtime_pairs=120,
                    seeds=1, distinct=120, fallback=0, source_passes=1)
    if build == 69:
        expected.update(direct=1, **{"async": 1})
    if (log.count("build=") != 1 or "FAIL" in log or
            any(fields.get(key) != str(value) for key, value in expected.items()) or
            log.count("rc=0 resolution=2 dynamic_range=2") != 6 or
            "runtime_pairs=120 seeds=1 released=1" not in log or
            "blank=confirmed released=1" not in log or "COMPLETE" not in log):
        raise ValueError(f"{path} incomplete or failed capture")
    signatures = re.findall(r"pair=(0|119) mid=([01]) signature=([0-9a-f]+)", log)
    if [(i, mid) for i, mid, _ in signatures] != [(i, mid) for i in ("0", "119") for mid in ("0", "1")]:
        raise ValueError(f"{path} missing first or final samples")
    fps = 239e6 / int(fields["duration_us"])
    live = (int(fields["tracked_peak"]) + int(fields["viewer_live"])) / 2**20
    print(f"Lab {build} {fields['scene']} {fps:.3f} fps, {live:.3f} MiB, "
          f"mid {int(fields['mid_mean_us'])/1000:.3f} ms, late {fields['late']}/239")
    return fields["scene"], signatures, fps, live


if __name__ == "__main__":
    if len(argv) != 3:
        raise SystemExit("usage: python3 compare69.py LAB68_LOG LAB69_LOG")
    old, new = read(argv[1], 68), read(argv[2], 69)
    if old[:2] != new[:2]:
        raise SystemExit("Scene or sampled signatures differ")
    print(f"Matched samples, {100*(new[2]/old[2]-1):+.2f}% fps, {new[3]-old[3]:+.3f} MiB")
