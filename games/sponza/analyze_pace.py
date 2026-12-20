"""Analyze paired runs from builds 9 through 13. Time distributions are milliseconds."""
import argparse
from pathlib import Path
import struct

import numpy as np


def read_trace(data):
    magic, count, size, lost = struct.unpack_from("<4sIII", data)
    if (magic, size, lost) != (b"OSP1", 200, 0) or count not in (4314, 5754) or len(data) != 16+count*size:
        raise ValueError("Missing, dropped or unexpected flip records")
    r = np.frombuffer(data, dtype="<u8", offset=16).reshape(count, 25).astype(np.int64)
    no_fg = (0, 2) if count == 5754 else (0,)
    expected = [(mode, camera, gen, int(frame == 0))
                for mode in (1, 3) for camera in range(1, 7) for frame in range(240)
                for gen in (no_fg if mode == 1 else (1, 0) if frame else (0,))]
    if (not np.array_equal(r[:, 1:5], expected) or not np.all(np.diff(r[:, 0]) == 1)
            or not np.array_equal(r[:, 0], r[:, 11])):
        raise ValueError("Unexpected tag, view, cut or order")
    if (np.any(np.diff(r[:, 5:8], axis=1) < 0) or np.any(r[1:, 6] < r[:-1, 7])
            or np.any((np.diff(r[:, 5]) == 0) != ((r[:-1, 3] == 1) | (r[1:, 3] == 2)))
            or np.any(np.diff(r[:, 5]) < 0)):
        raise ValueError("Inconsistent sample, submission or confirmation times")
    return r


def report(name, us):
    values = np.asarray(us)/1000
    if not len(values):
        return
    stats = [values.mean(), *np.percentile(values, [0, 50, 95, 99, 100])]
    print(f"{name:24s} {len(values):5d}", *(f"{x:8.3f}" for x in stats))


def describe(r, event):
    print("                              N     mean      min   median      p95      p99      max")
    for mode in (1, 3):
        mask = r[:, 1] == mode
        if np.any(mask & (r[:, 3] == 2)):
            print("FG off, including explicit holds")
            report("physical refresh", np.diff(event[mask]))
            mask &= r[:, 3] != 2
        rows, times = r[mask], event[mask]
        print("FG", "on" if mode == 3 else "off")
        gen = rows[:, 3] == 1
        dt = np.diff(times)
        cuts = rows[1:, 4] == 1
        restart = (rows[:-1, 4] == 1) & gen[1:]
        stable = ~(cuts | restart)
        budget = 1e6/(60 if mode == 3 else 30)
        report("interval all", dt)
        report("interval at cut", dt[cuts])
        report("first midpoint", dt[restart])
        report("steady interval", dt[stable])
        for j in np.flatnonzero(restart):
            print(f"View {rows[j, 2]} first midpoint {dt[j]/1000:.3f} ms")
        if mode == 3:
            report("real to midpoint", dt[gen[1:]])
            report("midpoint to real", dt[stable & ~gen[1:]])
        print(f"Rate {1e6/dt.mean():.3f} Hz, intervals >1.5 periods",
              int((dt > budget*1.5).sum()), "steady", int((dt[stable] > budget*1.5).sum()))
        print("Intervals under 25 ms", int((dt < 25000).sum()))
        real = ~gen & (rows[:, 4] == 0)
        report("sample to submit real", rows[real, 6] - rows[real, 5])
        report("sample to flip real", times[real] - rows[real, 5])
        report("submit to flip real", times[real] - rows[real, 6])
        report("flip to poll real", rows[real, 7] - times[real])
        report("sample to midpoint", times[gen] - rows[gen, 5])


def clock(r, hz):
    if hz <= 0:
        raise ValueError("Supply the console TSC frequency")
    scale = 1e6/hz
    # The observed counter is read just after the process clock. Check
    # the slope and every event before interpreting status word 2.
    elapsed = (r[-1, 24] - r[0, 24])*scale
    if abs(elapsed - (r[-1, 7] - r[0, 7])) > 1000:
        raise ValueError("TSC does not track the observation clock")
    t = r[:, 7] - (r[:, 24] - r[:, 10])*scale
    if (np.any(np.diff(r[:, 10]) <= 0) or np.any(t < r[:, 6]-10)
            or np.any(t > r[:, 7]+10)):
        raise ValueError("Status counter is not bounded by submit and poll")
    # Build 9 exposes both process microseconds and an absolute tick
    # counter. Require independent agreement and use the process time.
    if np.max(np.abs(t - r[:, 9])) > 25 or np.any(np.diff(r[:, 9]) <= 0):
        raise ValueError("VideoOut process time and calibrated TSC disagree")
    if np.any(r[:, 9] < r[:, 6]) or np.any(r[:, 9] > r[:, 7]):
        raise ValueError("Process time outside submission and confirmation")
    return r[:, 9]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("hz", type=int, help="tsc_hz reported by the viewer")
    args = parser.parse_args()
    records = read_trace(args.trace.read_bytes())
    describe(records, clock(records, args.hz))
