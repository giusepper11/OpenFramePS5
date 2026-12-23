"""Validate one Lab 79 run and export only numeric measurements, never system logs."""
import csv
from pathlib import Path
import re
import sys

METRICS = ("producer", "display", "wait", "lease", "generation", "start_to_flip", "conversion")
WINDOWS = ((0, 60), (1, 60), (2, 60), (3, 60), (4, 60), (4, 10), (0, 9000), (3, 9000))


def analyze(text):
    if "Possible gap" in text:
        raise ValueError("Capture reported lost telemetry")
    rows = iter(line.split("[PresentLab] 79 ", 1)[1].strip()
                for line in text.splitlines() if "[PresentLab] 79 " in line)

    def read(pattern):
        row = next(rows, "")
        match = re.fullmatch(pattern, row)
        if not match:
            raise ValueError(f"Missing or unexpected Lab 79 record, expected {pattern}")
        return tuple(map(int, match.groups()))

    read(r"start 0\.4\.0 Hangar SDR Flow33")
    renderer = read(r"renderer=(\d+) inputs=(\d+) display=(\d+) commands=(\d+)")
    metrics, traces, ledger = [], [], []
    for view, (phase, n) in enumerate(WINDOWS, 1):
        read(f"begin phase={phase} view={view} n={n}")
        last = 0
        for index in sorted({1, 2, 3, n, *range(900, n, 900)}):
            frame, start, done, mid, real = read(
                rf"trace view={view} id=(\d+) start=(\d+) done=(\d+) mid=(\d+) real=(\d+)")
            expected = index + 1 + (2 if phase == 4 and index >= 4 else 0)
            if frame != expected or not (start <= done < real and last < real):
                raise ValueError("Incorrect frame sequence or timestamps")
            if not (done < mid < real if phase == 3 else mid == 0):
                raise ValueError("Unexpected midpoint timestamp")
            last = real
            traces.append((view, phase, frame, start, done, mid, real))
        for m, name in enumerate(METRICS):
            count = n * (2 if phase == 3 and name == "display" else 1)
            p50, p95, maximum, total = read(
                rf"phase={phase} metric={m} n={count} us=(\d+)/(\d+)/(\d+) sum=(\d+)")
            if not (p50 <= p95 <= maximum <= total <= maximum * count):
                raise ValueError("Inconsistent interval statistics")
            if name in ("producer", "display") and not total:
                raise ValueError("Missing clock")
            metrics.append((view, phase, name, count, p50, p95, maximum, total))
        pairs, takes, drops, peak, misses, fallback, resets, bypass, changes = read(
            rf"end view={view} pairs=(\d+) lease=(\d+)/(\d+) peak=(\d+) miss=(\d+) "
            r"fallback=(\d+) resets=(\d+) bypass=(\d+) changes=(\d+)")
        expected = 0 if phase == 0 else n if phase == 4 else n + 1
        if takes != drops or takes != expected or peak != (2 if phase else 0) or fallback or bypass:
            raise ValueError("Lease, clock or bypass mismatch")
        if pairs != (0 if phase < 2 else n - 6 if phase == 4 else n):
            raise ValueError("Incomplete generation")
        if resets != (4 if phase == 4 else 0) or changes != (n - 1 if phase == 2 else 0):
            raise ValueError("Recovery or offscreen content mismatch")
        requests, frees, sdk, midpoint, outstanding, viewer = read(
            rf"ledger view={view} requests=(\d+) frees=(\d+) sdk=(\d+) "
            r"mid=(\d+) remaining=(\d+) viewer=(\d+)")
        if requests != frees or outstanding or (phase < 2 and (requests or sdk or midpoint)):
            raise ValueError("Unbalanced or unexpected allocations")
        if phase >= 2 and not (requests and sdk and midpoint):
            raise ValueError("Missing SDK or midpoint allocation")
        ledger.append((view, phase, pairs, takes, drops, peak, misses, fallback, resets, bypass,
                       changes, requests, frees, sdk, midpoint, outstanding, viewer, *renderer[1:]))
    read("COMPLETE requesting shell exit")
    if next(rows, None) is not None:
        raise ValueError("Multiple runs in capture")
    return metrics, traces, ledger


def main(log, out):
    tables = analyze(Path(log).read_text(encoding="utf-8", errors="replace"))
    headers = {
        "metrics": "view phase metric count p50_us p95_us max_us total_us",
        "traces": "view phase frame start_us done_us midpoint_flip_us real_flip_us",
        "ledger": ("view phase pairs takes drops peak_leases misses fallback resets bypass changes "
                   "sdk_requests sdk_frees sdk_peak midpoint sdk_outstanding viewer_peak inputs display commands"),
    }
    folder = Path(out)
    folder.mkdir(parents=True, exist_ok=False)
    for (name, header), table in zip(headers.items(), tables):
        with (folder / (name + ".csv")).open("w", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(header.split())
            writer.writerows(table)
    for view, _, metric, count, _, _, _, total in tables[0]:
        if metric in ("producer", "display"):
            print(f"view {view} {metric} {count * 1e6 / total:.4f} Hz")


if __name__ == "__main__":
    main(*sys.argv[1:])
