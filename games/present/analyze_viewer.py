"""Read one Present Lab 4, 5 or 6 automatic run from stdin and emit per-phase CSV."""
import csv
import itertools
import re
import sys

GROUPS = (
    ("changed", "last"),
    ("real", "mid", "hold", "elapsed_us", "dt95", "dt99", "late", "compute95", "submit95", "fallback"),
    ("source_us", "source_dt95", "render95", "age50", "age95", "blocked", "producer_late"),
)


def analyze(lines):
    phases = itertools.product((2, 3, 4), (0, 1), (0, 1, 2))
    expected = [(key, group) for key in phases for group in GROUPS]
    rows = {}
    title = None
    complete = False
    index = 0
    handoff = False
    closed = 0
    for line in lines:
        if "[PresentLab] " not in line:
            continue
        msg = line.split("[PresentLab] ", 1)[1].strip()
        if msg.startswith("build="):
            match = re.match(r"build=4 (HANGAR RT|SPONZA) final BGRA8 ", msg)
            ngp = re.fullmatch(r"build=[567] (HANGAR RT|SPONZA) LSFG 4\.0 NGP1 3840x2160 flow=50 X2 SDR", msg)
            if ngp:
                handoff = msg.startswith(("build=6 ", "build=7 "))
                match = ngp
                groups = (GROUPS[0], ("distinct", "mid95", "mid_sig"), *GROUPS[1:])
                expected = [(key, group) for key in itertools.product((2, 3, 4), (0, 1), (0, 1, 2)) for group in groups]
            if title or not match:
                raise ValueError("Expected exactly one v4, v5 or v6 viewer build marker")
            title = match[1]
        elif msg.startswith("handoff "):
            n = closed + 2
            if not handoff or n > 4 or index != (closed + 1) * 24:
                raise ValueError("Unexpected handoff summary")
            # Two scenes, one direct and two X2 phases, each with a priming flip.
            flips = 2 * (121 + 241 + 241)
            slots = "/".join(str(len(range(i, flips, n)) if i < n else 0) for i in range(4))
            if msg != f"handoff buffers={n} slots={slots} retired={flips-1} blank=confirmed":
                raise ValueError(f"Invalid handoff for {n} buffers")
            closed += 1
        elif msg.startswith("COMPLETE "):
            if handoff and closed != 3:
                raise ValueError("Missing handoff confirmation")
            if not title or complete or index != len(expected):
                raise ValueError("Incomplete or duplicated run")
            complete = True
        elif msg.startswith("n="):
            if not title or complete or index >= len(expected):
                raise ValueError("Summary outside the expected run")
            key, group = expected[index]
            fields = dict(item.split("=", 1) for item in msg.split())
            if tuple(fields) != ("n", "scene", "mode", *group):
                raise ValueError(f"Unexpected fields for {key}")
            if tuple(int(fields[k]) for k in ("n", "scene", "mode")) != key:
                raise ValueError(f"Missing or reordered phase {key}")
            row = rows.setdefault(key, dict(zip(("n", "scene", "mode"), key)))
            for name in group:
                if name in ("last", "mid_sig"):
                    if not re.fullmatch("[a-f0-9]{8}", fields[name]):
                        raise ValueError("Malformed signature")
                    row[name] = fields[name]
                else:
                    if not fields[name].isdigit():
                        raise ValueError(f"Invalid {name}")
                    row[name] = int(fields[name])
            index += 1
        elif not msg.startswith("opening buffers="):
            raise ValueError(f"Unexpected diagnostic: {msg}")
    if not complete:
        raise ValueError("Missing COMPLETE")
    for key, row in rows.items():
        if row["real"] != 120 or row["hold"] or row["mid"] != (120 if key[2] else 0):
            raise ValueError(f"Unexpected flip counts in {key}")
        if not 0 < row["changed"] <= 120 or not row["elapsed_us"] or not row["source_us"]:
            raise ValueError(f"Missing motion or timing in {key}")
        if "distinct" in row:
            if row["distinct"] > row["mid"] or bool(row["mid95"]) != bool(row["mid"]):
                raise ValueError(f"Invalid NGP metrics in {key}")
            if row["mid"] and not row["distinct"]:
                print(f"No distinct midpoint samples in {key}", file=sys.stderr)
        if row["age50"] > row["age95"] or row["dt95"] > row["dt99"]:
            raise ValueError(f"Invalid percentiles in {key}")
    return list(rows.values())


if __name__ == "__main__":
    try:
        result = analyze(sys.stdin)
    except ValueError as error:
        sys.exit(str(error))
    writer = csv.DictWriter(sys.stdout, fieldnames=result[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(result)
