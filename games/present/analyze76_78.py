"""Summarize complete Present Lab 76 or 78 hardware logs."""
from math import ceil, log10
from pathlib import Path
import re
from statistics import mean
import sys


def analyze(text):
    rows = [s.split("[PresentLab] ", 1)[1] for s in text.splitlines() if "[PresentLab] " in s]
    scene = "76 start" in rows
    lab = 76 if scene else 78
    expected = ["flow=33", "flow=50"] if scene else [
        f"h={h} hdr={hdr}" for h in (1080, 1440, 2160) for hdr in (0, 1)]
    if not rows or rows[-1] != f"{lab} COMPLETE requesting shell exit":
        raise ValueError("Missing successful exit request")
    indices = [i for i, s in enumerate(rows) if s.startswith("76 flow=" if scene else "78 h=")]
    count = 120 if scene else 60
    if len(indices) != len(expected):
        raise ValueError("Incomplete profile set")
    for key, start, end in zip(expected, indices, indices[1:]+[len(rows)]):
        window = rows[start:end]
        if not window[0].startswith(f"{lab} {key} "):
            raise ValueError("Wrong profile order")
        pairs = [list(map(int, re.findall(r"\d+", s)[1:])) for s in window if s.startswith(f"{lab} pair=")]
        if len(pairs) != count or not any(s.endswith(" fallback=0") for s in window):
            raise ValueError("Incomplete timing or substituted clock")
        for i, (number, real, added, gpu, a, b, *levels) in enumerate(pairs):
            if number != i+int(scene) or real+added != gpu or min(real, added, a, b) <= 0:
                raise ValueError("Invalid pair")
            if not scene and (len(levels) != 2 or levels[0]>4 or
                              abs(levels[1]-(497 if key.endswith("1") else 255))>5):
                raise ValueError("Unexpected neutral levels")
        spans = sorted(p[3]/1e6 for p in pairs)
        dt = [v for p in pairs for v in p[4:6]]
        result = dict(profile=key, pairs=count, fps=1e6/mean(dt), max_us=max(dt),
                      over25=sum(v>25000 for v in dt), real=mean(p[1] for p in pairs)/1e6,
                      added=mean(p[2] for p in pairs)/1e6, avg=mean(spans),
                      p95=spans[ceil(.95*count)-1], maximum=max(spans))
        if scene:
            quality, = [s for s in window if s.startswith("76 sites=")]
            n, total, square, large, hud, hits = map(int, re.findall(r"\d+", quality)[1:])
            if n != 1036800 or hits != 18816:
                raise ValueError("Incomplete reference sample")
            result.update(mae=total/(3*n), psnr=10*log10(255**2*3*n/square),
                          large_percent=100*large/n, hud_mae=hud/(3*hits))
        yield result


if __name__ == "__main__":
    for path in sys.argv[1:]:
        for row in analyze(Path(path).read_text(encoding="utf-8")):
            print(" ".join(f"{k}={v:.4f}" if isinstance(v, float) else f"{k}={v}"
                           for k, v in row.items()))
