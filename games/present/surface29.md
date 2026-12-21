# Surface Lab 29 — X2 producer timing

The [PS5 measurements](ps5-v29-sponza.csv) cover ten Sponza windows
with LSFG 4.0 Flow 33, two Vulkan devices and three 1080p SDR slots.
Only X2 ran. The viewer used the [Lab 20 stream](surface20.md) with
the original midpoint output and no reference renders or synthetic
stalls. The experiment changes when the producer starts, leaving the
public generation and pacing APIs unchanged.

## Results

The four 300-pair windows each delivered 29.970 real frames/s and
59.940 flips/s with no late intervals. Times below are milliseconds.
The clock starts when the producer begins rendering B. First measures
the confirmed MID(A,B) flip and real measures the confirmed B flip.
Controller sampling, time waiting to start rendering and panel response
are outside this clock. Later starts reduce the age of a rendered
frame at display. The experiment cannot establish an equivalent
improvement in input latency.

| Phase | Start policy | Median offset | First p95 | Real p95 | Real p99 | Queue p05 |
|---:|---|---:|---:|---:|---:|---:|
| 6 | Fixed | 7.5 | 25.828 | 42.513 | 42.530 | 8.972 |
| 7 | Fixed | 16.0 | 17.348 | 34.035 | 34.048 | 6.177 |
| 8 | Feedback | 19.5 | 13.848 | 30.528 | 33.000 | 3.261 |
| 9 | Feedback | 20.0 | 13.817 | 30.500 | 32.942 | 3.226 |

Both feedback windows cut real p95 by about 12 ms (28.2%) against
7.5 ms and 3.5 ms against 16 ms. The fixed 16 ms control approximates
the earlier adaptive ceiling. These windows used one steady workload
and lasted about ten seconds each. Load changes still need testing.

The preceding sweep used 90 pairs per offset. Both late intervals
occurred in the initial pair, before any scheduled start. The 22 ms
offset gave the lowest real p95, with only 1.207 ms of queue wait at
p05. The feedback experiment limits the offset to 20 ms to leave more
time for variations in work.

| Phase | Fixed offset | First p95 | Real p95 | Queue p05 | Late intervals |
|---:|---:|---:|---:|---:|---:|
| 0 | 7.5 | 25.828 | 42.512 | 9.069 | 1 |
| 1 | 16 | 17.357 | 34.039 | 6.260 | 0 |
| 2 | 18 | 15.342 | 32.025 | 5.195 | 0 |
| 3 | 20 | 13.343 | 30.023 | 3.230 | 0 |
| 4 | 21 | 12.349 | 29.034 | 2.192 | 0 |
| 5 | 22 | 11.345 | 28.028 | 1.207 | 1 |

## Scheduling and checks

The first pair starts immediately after the seed. Subsequent offsets
are relative to the preceding confirmed MID. Feedback starts at 16 ms.
If either preceding flip interval exceeds 25.025 ms or the MID wait
is below 3 ms, the offset drops by 1.5 ms down to 7.5 ms. Otherwise
a wait of at least 4 ms adds 0.5 ms up to 20 ms. Intermediate waits
hold the setting. Synthetic C tests exercise the backoff path.

The CSV uses microseconds. The feedback flag selects this viewer policy
while the stream stays fixed (`auto=0`). The queue statistic measures
time from just before MID submission to its flip timestamp. Wake delay
measures producer start relative to its scheduled time. Both exclude
the first pair. Latency and cadence include all pairs after the seed.
Final sampled real and midpoint signatures matched across equal-length
windows. VideoOut confirmed 3,480 measured flips and ten seeds, followed
by a blank and normal process exit.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction). The host
Vulkan check exercises the imported generation path. Flip timing
requires PS5 hardware. For the optional Hangar slot, verify idle state,
backup and installation readback. Capture the complete run, confirm
exit and verify the restored image by SHA-256. Keep raw logs, assets
and packages private.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench29
OF_SURFACE29=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab29 < viewer.log > lab29.csv
```
