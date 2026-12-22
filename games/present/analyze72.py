"""Validate a complete Lab 72 console log against a matching Lab 69 launch."""
import argparse
from pathlib import Path
import re
from statistics import mean


def require(ok, message):
    if not ok:
        raise ValueError(message)


def analyze(log, reference, seconds=1800):
    marker = re.findall(r"build=72 scene=(HangarRT|Sponza) ", log)
    require(len(marker) == 1 and f"build=69 scene={marker[0]} " in reference, "scene mismatch")
    require("FAIL" not in log and "AppCrash" not in log and "# signal:" not in log, "failed run")
    require("fallback_sdr1080=confirmed restored_pq2160=registered" in log, "missing SDR flip")
    require("stage=restored rc=0 resolution=2 dynamic_range=2" in log, "missing HDR restore")
    windows = re.findall(r"window=(\d+) elapsed_ms=(\d+) bytes=(\d+) toggle=1 bypass=1", log)
    require(windows and int(windows[-1][1]) >= seconds*1000, "short run")
    n = len(windows)
    previous = 0
    for i, (index, elapsed, size) in enumerate(windows, 1):
        require(int(index) == i and int(elapsed) > previous, "window order")
        require(int(size) == 170*1024**2, "allocation drift")
        previous = int(elapsed)
    signatures = r"pair=(0|119) mid=([01]) signature=([0-9a-f]+)"
    expected = re.findall(signatures, reference)
    require(len(expected) == 4 and re.findall(signatures, log) == expected*n, "signature mismatch")
    for stage in ("real", "mid"):
        require(log.count(f"stage={stage} rc=0 resolution=2 dynamic_range=2") == n*2, "output mode")
    rows = re.findall(r"pairs=120 duration_us=(\d+) intervals=239 late=(\d+) fallback=(\d+) "
                      r"distinct=120 mid_mean_us=(\d+) mid_max_us=(\d+)", log)
    require(len(rows) == n, "incomplete telemetry")
    durations, late, fallback, mids, maxima = zip(*(map(int, row) for row in rows))
    require(f"runtime_pairs={n*120} seeds={n} released=1" in log and
            "blank=confirmed released=1" in log and "COMPLETE requesting shell exit" in log,
            "incomplete shutdown")
    pid = re.findall(r"<(\d+)> EXEC /app0/eboot.bin", log)
    require(len(pid) == 1 and f"NOTE_EXIT received : pid=0x{int(pid[0]):x}" in log, "process exit")
    # Per-window intervals omit the reset and the first flip of each window.
    return dict(scene=marker[0], windows=n, pairs=n*120, seconds=previous/1000,
                fps=round(n*239e6/sum(durations), 3), late=sum(late), intervals=n*239,
                timestamp_fallback=sum(fallback), midpoint_ms=round(mean(mids)/1000, 3),
                worst_ms=max(maxima)/1000)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("--seconds", type=int, default=1800)
    args = parser.parse_args()
    print(analyze(args.log.read_text(encoding="utf-8-sig"),
                  args.reference.read_text(encoding="utf-8-sig"), args.seconds))
