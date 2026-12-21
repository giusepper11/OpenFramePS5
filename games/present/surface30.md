# Surface Lab 30 — Variable input cadence in X2

This experiment compares two presentation schedules in Sponza with
LSFG 4.0 Flow 33 and 1080p SDR output. Both use the unfiltered X2 path.
Each replay contains 420 pairs with one seed and seven consecutive
60-pair windows. The nominal input rates are 30, 25, 30, 20, 30, 15
and 30 FPS. The graph stays live across all six rate transitions.

## PS5 results

The [14 measured windows](ps5-v30-sponza.csv) include three returns
to nominal 30 FPS per replay. All six returned to 59.940 flips/s.
Each return qualified from the first pair and all 120 intervals in
each return window took one refresh. The initial window of each
replay had one two-refresh interval during startup.

| Input target | Immediate flips/s | Spaced flips/s | Immediate real p95 (ms) | Spaced real p95 (ms) |
|---|---:|---:|---:|---:|
| 30 initial | 59.445 | 59.445 | 33.441 | 33.442 |
| 25 | 49.950 | 49.950 | 40.451 | 43.289 |
| 30 after 25 | 59.940 | 59.940 | 32.440 | 32.423 |
| 20 | 39.960 | 39.960 | 30.026 | 30.527 |
| 30 after 20 | 59.940 | 59.940 | 32.436 | 32.442 |
| 15 | 29.970 | 29.846 | 30.534 | 47.215 |
| 30 after 15 | 59.940 | 59.940 | 32.441 | 33.443 |

At 14.985 measured publications/s, immediate presentation produced
60 single-refresh and 60 three-refresh intervals. Spacing yielded
119 two-refresh intervals and one three-refresh interval. This made
delivery more regular at a cost of 16.681 ms in real p95. Midpoint
p95 stayed near 13.85 ms. Keep spacing experimental when prioritizing
low latency. The extra wait triggered only in the 15 FPS segment, so
differences at 25 and 20 FPS cannot be attributed to that wait.

The console confirmed 840 real frames, 840 midpoints and two seeds,
followed by a blank and normal exit. Both replays had matching final
sampled signatures, zero blocked source slots, no timestamp fallbacks
and no switch to Direct. This short synthetic test does not establish
behavior under GPU saturation or unpredictable game stalls.

## Protocol

The producer uses [Lab 29 flip feedback](surface29.md) at 30 FPS.
During each simulated drop it schedules source starts on an absolute
clock using 1,001,000 microseconds per nominal second. The source
trajectory advances by frame index. The drops are synthetic and do
not model extra rendering work or change the physical display mode.

The viewer observes publication timestamps. After a gap of at least
37 ms it resets the requested feedback offset to 16 ms. The synthetic
clock takes precedence until the cap ends. The presentation policy
does not read the upcoming rate.

- Phase 0 submits each real frame as soon as it is ready after MID.
- Phase 1 uses the same path unless the gap between source publications
  reaches 58.4 ms. Then it waits until at least 22 ms after the confirmed
  MID timestamp before submitting the real frame. At nominal 15 FPS
  this aims for two refreshes per image instead of alternating long and
  short intervals. It can increase time to the real endpoint.

The **ideal** X2 outputs for 30, 25, 20 and 15 FPS are approximately
60, 50, 40 and 30 flips/s. A fixed 60 Hz display needs unequal refresh
counts for some of these rates. A two-refresh interval alone does not
establish a missed deadline.

## Reading the CSV

Each row represents one window. Times are in microseconds.

- `source_fps` uses the 59 internal publication gaps. `fps` uses 120
  confirmed flip intervals, including the transition from the previous
  window. The two rates can differ slightly from an exact 1:2 ratio.
- `one`, `two`, `three` and `longer` group intervals by approximate
  refresh count using upper boundaries of 25,025, 41,708 and 58,392 µs.
  `spaced` counts real frames eligible for the extra wait in phase 1.
- `recovery` is the one-based first pair of the earliest run of ten
  consecutive pairs with both intervals at most 25,025 µs. Zero means
  no qualifying run. Use this field in the return-to-30 windows.
- `first` and `endpoint` measure p95 time from producer start to the
  midpoint and real flips respectively. They exclude controller and
  panel latency.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction). The host
checks exercise timing arithmetic, synthetic logs and imported Vulkan
history. Hardware measurements require the complete PS5 run. For the
optional Hangar slot, verify an idle console and backup before replacing
the title. Read back the installation, capture both phases, confirm exit
and verify the restored image by SHA-256. Keep private assets, packages
and logs local.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench30
OF_SURFACE30=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab30 < viewer.log > lab30.csv
```
