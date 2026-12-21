# Surface Lab 10 — Hangar RT render-to-flip timing

This experiment varies the producer start time and Hangar lighting while
keeping the [Lab 9](surface9.md) LSFG 4.0 graph, two Vulkan devices,
shared inputs, three display slots and 1080p SDR output. The private
NGP1 graph still uses 3840×2160 and flow 50. The lighting change affects
the source renderer only.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Leave other surface
variants unset and choose a fresh output directory.

```sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench10
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE10=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab10 < viewer.log > lab10.csv
```

The short lavapipe test switches lighting across the Direct/X2 reset,
checks imported frame history and compares tiled output to linear pixels.
The parser tests use synthetic logs. Keep the pack and package private.
On an idle console, verify a Hangar backup and the installed test image
by readback. Capture the full automatic run without pad input. Circle
aborts. Confirm exit before restoring and verifying the backup.

## Protocol

Phase 0 warms up for 120 pairs. Each short phase then replays the same
240 source intervals. Profile 3 uses ray-traced shadows and reflections.
Profile 1 keeps shadows and drops reflections. A repeat period of 4 or 1
adds a second complete render at the same tick every fourth input or
every input. These synthetic bursts are included in render time.
Phase 12 runs 1,800 pairs. Each phase excludes its seed flip but includes
the first interval, when the producer starts immediately. Subsequent
starts are scheduled relative to the preceding MID flip in X2 or REAL
flip in Direct. Delay zero still requires flip confirmation.

For each input B the clock starts just before the producer begins work.
The first flip uses B either as the newer endpoint of MID(A,B) in X2 or
as REAL(B) in Direct. The REAL flip always shows B itself. Both durations
include rendering, synchronization and waiting for VideoOut. Each sample
is paired by input before taking nearest-rank percentiles. The MID depicts
an earlier scene time than B. A flip timestamp cannot establish when an
input becomes perceptible or measure controller or panel latency.
The CSV reports times in microseconds. Late intervals exceed 25.025 ms
in X2 or 41.708 ms in Direct. Each setting runs once in fixed order.

## PS5 Slim 13.60

The [complete CSV](ps5-v10-hangar.csv) includes warm-up. The table
uses milliseconds and p95 for render, first flip and REAL flip.
Repeat is the period in source frames, zero for normal load.

| Phase | Mode | Lighting | Delay | Repeat | Flips/s | Render | First | REAL | Late |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | Direct | Both | 7.5 | 0 | 29.970 | 16.907 | 25.846 | 25.846 | 0 |
| 2 | X2 | Both | 7.5 | 0 | 59.815 | 16.897 | 25.833 | 42.518 | 1 |
| 3 | X2 | Both | 8.5 | 0 | 55.543 | 16.943 | 41.443 | 58.128 | 38 |
| 4 | X2 | Both | 9.5 | 0 | 47.713 | 16.909 | 40.518 | 57.202 | 123 |
| 5 | X2 | Both | 11 | 0 | 44.263 | 16.951 | 39.003 | 55.688 | 170 |
| 6 | X2 | Shadows | 7.5 | 0 | 59.815 | 6.008 | 25.823 | 42.507 | 1 |
| 7 | X2 | Shadows | 14 | 0 | 59.815 | 7.111 | 19.336 | 36.020 | 1 |
| 8 | X2 | Both | 7.5 | 4 | 53.083 | 31.849 | 42.448 | 59.136 | 61 |
| 9 | X2 | Shadows | 7.5 | 4 | 59.815 | 12.912 | 25.834 | 42.518 | 1 |
| 10 | X2 | Shadows | 7.5 | 1 | 59.815 | 13.086 | 25.838 | 42.521 | 1 |
| 11 | X2 | Shadows | 0 | 1 | 59.816 | 13.030 | 33.246 | 49.928 | 1 |
| 12 | X2 | Shadows | 14 | 0 | 59.923 | 7.111 | 19.333 | 36.019 | 1 |

With both effects, 7.5 ms gave the highest X2 throughput tested.
Moving the start just 1 ms later increased late intervals from 1 to
38 out of 480. The 7.5 ms X2 first flip was within 0.013 ms of Direct
at p95, while the REAL flip took an additional 16.672 ms.

Dropping reflections alone reduced render work but barely changed
the two flip timings at 7.5 ms. Moving the shadows-only start to 14 ms
then reduced REAL p95 by 6.487 ms between phases 6 and 7. Under repeated
rendering, the shadows-only profile maintained cadence at 7.5 ms even
with two renders per input. Starting immediately increased REAL p95
by 7.407 ms at that load. The 14 ms setting was only tested at normal
load. No single delay is established for all workloads.

Phase 12 confirmed 1,800 REAL and 1,800 MID flips in 60.076683 s.
The interval p99 was 16.698 ms and the maximum was 33.366 ms.
MID work p95 was 8.239 ms. All phases had zero holds, blocked slots
and timestamp fallbacks. Every timed REAL changed the sampled grid
and every MID passed the distinctness check. This does not assess
visual quality. Tracked Hangar and graph allocations stayed constant
at phase boundaries. Including seeds, the three slots recorded
2,965 / 2,964 / 2,964 confirmations with 8,892 retirements and a
confirmed blank. The process exited normally and the restored
Hangar image matched the backup by SHA-256.
