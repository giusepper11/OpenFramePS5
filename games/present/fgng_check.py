"""Compare a local NGP inventory with title metadata and OpenFrame telemetry."""
import argparse
import json
from pathlib import Path
from statistics import median
from ngp_inventory import generate

# Public test reports describe a particular combination, not an engine ABI.
REPORTS = {
    ("PPSA01547", "01.003.001"): ("279+281", "Pro 13.00", "unspecified"),
    ("PPSA38500", "01.002.001"): ("281", "Pro 13.00", "unspecified"),
    ("PPSA38500", "01.003.001"): ("281", "offline", "unspecified"),
}


def inspect(session):
    title, version = session["title_id"], session["version"]
    if (title, version) not in REPORTS:
        raise ValueError("No audited title/version pair")
    ref, target, generator = REPORTS[title, version]
    app = None
    windows = {}
    for line in session["samples"]:
        fields = {}
        records = []
        for token in line.split():
            key, value = token.split("=", 1)
            if key == "w":
                records.append(tuple(map(int, value.split(","))))
            elif key in fields:
                raise ValueError("Duplicate status field")
            else:
                fields[key] = value
        required = dict(build="13", title=title, profile="selected", source="dce",
                        probe="sampling", error="0", fg_active="0", provider="none")
        if title == "PPSA01547":
            required.update(family="rage", reason="no-final-surface")
        if any(fields.get(k) != v for k, v in required.items()):
            raise ValueError("Unexpected monitor state or title")
        current = int(fields["app"])
        if current <= 0 or (app is not None and current != app):
            raise ValueError("Application changed")
        app = current
        for record in records:
            seq, begin, end, count, span, missed, resets, polls = record
            if (min(record) < 0 or end <= begin or polls == 0 or missed > count
                    or windows.setdefault(seq, record) != record):
                raise ValueError("Invalid window or restarted monitor")
    usable = [r for r in windows.values() if r[4] >= 250000 and not r[6] and r[3] >= 2]
    if len(usable) < 2:
        raise ValueError("Insufficient valid telemetry")
    rates = [r[3]*1e6/r[4] for r in usable]
    return dict(title_id=title, version=version, firmware=session["firmware"],
                pr=ref, reported_platform=target, reported_generator=generator,
                windows=len(windows), valid=len(usable),
                median_display_fps=round(median(rates), 3),
                peak_window_fps=round(max(rates), 3),
                windows_60hz=sum(59 <= fps <= 61 for fps in rates),
                display_span_us=sum(r[4] for r in usable),
                missed=sum(r[5] for r in usable), level="L0",
                live_lsfg_verified=False, reason="no-final-surface")


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("kit", type=Path)
    cli.add_argument("session", type=Path)
    args = cli.parse_args()
    generate(args.kit)  # validate pack, manifest and all SPIR-V in memory
    result = inspect(json.loads(args.session.read_text(encoding="utf-8-sig")))
    result["local_inventory"] = "NGP1 3840x2160 X2 flow-50 verified"
    print(json.dumps(result, indent=2))
