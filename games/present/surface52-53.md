# Labs 52 and 53 — continuous Hangar RT presentation

[Labs 54–56](surface54-56.md) test recovery and a native presenter.

Use the [Lab 51 prerequisites and private auto directory](surface51.md).
Keep the source and display at 1920×1080 SDR. Only the internal Flow 33
graph changes. Each package runs two controller phases on the same plan.
The default Lab 51 build stays available with `OF_CONT52` unset.

```bash
export OF_AUTO51="$PWD/private-auto51"
for plan in normal ramp burst; do
    OF_CONT52=1 OF_AUTO51_TEST="$plan" bash games/present/package_viewer.sh hangar \
        "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$plan" || exit 1
done
```

Follow the [console checks](surface48-50.md) and collect one launch per
log. The build marker is 52. The stream records identify labs 52 and 53.

```bash
bash games/present/check.sh
python3 -B games/present/test_analyze_lab52.py
for plan in normal ramp burst; do
    python3 -B games/present/analyze_lab52.py "$plan" "$plan.log" > "$plan.csv" || exit 1
done
```

Both phases start from the same source sequence in 2160p. Each has one
seed flip and one producer lifetime. The display queue, camera and source
sequence continue across reporting boundaries. Retain the last real image
in direct mode so generation can restart with two adjacent endpoints.
After the confirmed real flip, a size change reopens the graph. The next
generated pair seeds native history if the graph changed or skipped inputs.
Log the accumulated windows only after the producer joins.

* Lab 52 uses Lab 51's decision every 60 pairs. Real intervals above
  41.708 ms count as late. It retains the original allowance of one late
  pair per window for comparison.
* Lab 53 samples completed pairs. Three hits in four at 24.5, 26 or
  28 ms select 1440p, 1080p or direct respectively. A second rule ignores
  the first two pairs after startup or a change, then drops one tier for
  four late real intervals in eight. A transition clears pressure history.
  Recovery takes 60 consecutive on-time pairs under 26.5, 24.5 or 23 ms
  from direct, 1080p or 1440p respectively.

The synthetic workload follows source IDs. The controller only sees
producer wall time (including CPU and waits) and confirmed real intervals.
Each row covers 60 real pairs including the interval from the previous
window. Reaction offsets are one-based within a row. A change on pair
three affects pair four. The last decision has no subsequent pair to draw.
Setup time excludes later seeding. The first interval and maximum real
interval include all presentation delays. Compare rates by summing counts
and elapsed microseconds, including direct pairs and excluding the seed.

## PS5 results

One paired launch per plan, always Lab 52 first. The two phases completed
2,640 pairs each with no holds or fallback timestamps. Late counts refer
to real intervals above 41.708 ms, including the first pair. Rates include
all graph and direct transitions within a phase.

| Plan | Lab | Real pairs | Generated | Late | Real FPS | Output FPS |
|---|---:|---:|---:|---:|---:|---:|
| Normal | 52 | 360 | 360 | 1 | 29.928 | 59.857 |
| Normal | 53 | 360 | 360 | 1 | 29.928 | 59.857 |
| Ramp | 52 | 1,320 | 1,080 | 117 | 28.688 | 52.160 |
| Ramp | 53 | 1,320 | 1,083 | 23 | 29.700 | 54.068 |
| Burst | 52 | 960 | 720 | 63 | 28.989 | 50.730 |
| Burst | 53 | 960 | 726 | 21 | 29.631 | 52.039 |

Both normal runs stayed at 2160p. After the initial window the first real
interval of each window was 33.348–33.370 ms. At the first 27 ms ramp
window Lab 53 switched to 1080p after three pairs and recorded 4 late
intervals versus 40 for Lab 52. At the first 30 ms window it switched to
direct after three pairs, preserving 29.239 real FPS versus 19.980.

At the 32 ms burst Lab 53 recorded 26.640 real and 27.972 output FPS
versus 19.980 real and 39.960 output FPS. Disabling interpolation protected
source cadence at a cost in displayed frames. The 60-pair recovery also
re-enabled X2 immediately before a new pressure spike, then returned to
direct three pairs later. Real intervals reached 66.734 ms on resumption
in the ramp. The improvement at normal reporting boundaries does not
eliminate this restart cost. These runs test one scene with synthetic
extra work and provide no new reference-image quality measurement.
