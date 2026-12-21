# Surface Lab 11 — Adaptive producer timing

This opt-in experiment keeps the [Lab 10](surface10.md) Hangar scene,
dual Vulkan devices, three 1080p SDR slots and LSFG 4.0 X2 graph
(NGP1, 3840×2160 internally, flow 50). The controller only schedules
the producer. It never changes lighting or the graph.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Select only surface 11
and use a fresh output directory.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench11
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE11=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab11 < viewer.log > lab11.csv
```

The C tests exercise synthetic timing, including saturation, reaction to
spikes and recovery. The short lavapipe check covers frame import and
pixel comparisons. Parser tests use synthetic logs. Keep packages and
raw logs private. Verify the backup on an idle console, verify installation
by readback and capture the automatic run without pad input. Circle aborts.
Confirm exit before restoring and verifying the original image.

## Controller and protocol

After each confirmed midpoint, the producer starts the next input at
a scheduled offset from that flip. The controller tracks the largest
paired sum of producer work and midpoint work in the last eight inputs.
These wall times include GPU waits. It subtracts that peak from 32.6 ms,
leaving about 0.77 ms of two refreshes for other work. The offset stays
between 7 and 16 ms. It starts at most at 7.5 ms, falls immediately and
rises by at most 0.5 ms per input. These are experimental tuning choices.
Each phase resets history. The first input after the seed starts immediately,
so N measured pairs produce N−1 scheduled offsets.

The [CSV](ps5-v11-hangar.csv) uses microseconds. Delay zero selects
adaptive timing. Low, median and high describe requested offsets.
REAL and first measure render start to VideoOut confirmation of the
source and its preceding midpoint respectively. Neither measures
controller response or physical display latency. Late intervals exceed
25.025 ms. The warm-up uses 120 pairs. Subsequent comparisons replay
the same ticks in fixed then adaptive order. Lighting 3 uses shadows
and reflections, 1 uses shadows only and 4 alternates those profiles
every 60 ticks. Repeat 4 adds a second render of every fourth input
at the same tick. Both workload changes are synthetic. The controller
receives no advance notice. Phase 9 runs 1,800 pairs with both effects.

## PS5 Slim 13.60

Offset is the median scheduled delay. All timings are milliseconds.
Both means shadows and reflections. Burst uses both effects.

| Phase | Lighting/load | Timing | Offset | Flips/s | REAL p50 | REAL p95 | REAL p99 | Late |
|---|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Both | Fixed | 7.5 | 59.878 | 42.442 | 42.522 | 42.540 | 1/960 |
| 2 | Both | Adaptive | 8.566 | 59.261 | 41.393 | 42.560 | 57.032 | 11/960 |
| 3 | Shadows | Fixed | 14 | 59.815 | 35.943 | 36.021 | 36.040 | 1/480 |
| 4 | Shadows | Adaptive | 16 | 59.815 | 33.944 | 36.942 | 41.944 | 1/480 |
| 5 | Alternating | Fixed | 7.5 | 59.878 | 42.442 | 42.515 | 42.541 | 1/960 |
| 6 | Alternating | Adaptive | 10.719 | 59.322 | 39.295 | 42.469 | 57.021 | 10/960 |
| 7 | Burst | Fixed | 7.5 | 53.182 | 42.445 | 59.140 | 59.198 | 61/480 |
| 8 | Burst | Adaptive | 7 | 53.182 | 42.945 | 59.652 | 59.711 | 61/480 |
| 9 | Both | Adaptive | 8.62 | 59.347 | 41.363 | 42.573 | 57.045 | 36/3600 |

Keep 7.5 ms fixed as the full RT reference. Feedback reduced median
render-to-REAL time by 1.049 ms with both effects but raised p99 by
14.492 ms. Alternating lighting saved 3.147 ms at the median with nine
additional late intervals. Shadows alone reached the 16 ms ceiling
after 17 adjustments and saved 1.999 ms at the median with unchanged
cadence. Its p95 and p99 include the startup ramp. The periodic extra
render kept the rolling peak high enough to hold the offset at 7 ms.
Both burst runs recorded 61 late intervals. Each comparison used one
fixed-order pair, so the results do not isolate run-order effects.

The sustained full RT run confirmed 1,800 REAL and 1,800 MID flips in
60.660603 seconds. Feedback changed the offset 474 times within
7.000–10.818 ms. One percent of intervals were late. The first-flip
p95 was 25.888 ms and MID work p95 was 8.233 ms.

All phases recorded zero holds, blocked slots and timestamp fallbacks.
Every timed REAL changed the grid and every MID passed the sampled
distinctness check. Paired final grid signatures matched. This does
not establish full image equivalence. Tracked renderer and graph bytes
were unchanged at phase boundaries. Including seeds, the three slots
confirmed 3,204 / 3,203 / 3,203 flips with 9,609 retirements and a final
blank. Normal exit and Hangar restoration by SHA-256 were verified.
