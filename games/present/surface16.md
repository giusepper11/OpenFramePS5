# Surface Lab 16 — Integrated Flow 33 profile

This opt-in Hangar RT experiment combines the [Lab 12 timing policy](surface12.md)
and [Lab 13 recovery policy](surface13.md) with the Flow 33 graph
evaluated in [Lab 14](surface14.md) and [Lab 15](surface15.md). Only
Flow 33 opens on the console. Both ray-traced lighting effects stay on.
The presenter uses three 1080p SDR slots, two Vulkan devices and LSFG
4.0 X2 with a 3840×2160 internal graph. Direct keeps the graph allocated.

## Reproduction

Follow the [Lab 14 prerequisites](surface14.md#reproduction) with the
verified private kit. Select only surface 16 and choose a fresh output
directory. Keep packs, generated headers, binaries and logs private.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench16
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE16=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab16 < viewer.log > lab16.csv
```

The standalone tests use synthetic logs and a 5,400-input timing
simulation. The short lavapipe test skips a midpoint, resumes Flow 33
on adjacent inputs and compares tiled and linear output. On an idle
console verify a backup and read back the installation before launch.
Capture the full automatic run without pad input. Circle aborts.
Confirm exit before restoring and verifying the original image.

## Integration and protocol

The control uses continuous X2 and a fixed 7.5 ms producer offset
after MID. The integrated policy uses the last eight combined render
and MID durations and adjusts the delay after late intervals. Two
consecutive producer durations of at least 24 ms trigger Direct.
In Direct the producer starts immediately after each confirmed REAL.
After 12 consecutive durations at or below 18 ms, interpolation
resumes with the last Direct source and the current input. Timing
history and extra margin reset on return. Cumulative events and peak
margin remain available in the phase summary. Only scheduled X2
offsets contribute to the delay distribution.

Phase 0 warms up for 120 pairs. Phases 1–6 replay three workloads,
fixed first and integrated second. Normal rendering uses one render
per input. Isolated spikes repeat the render every fourth input.
Sustained overload repeats it on ticks 61–180 of each 300-input
cycle. Both load patterns are synthetic. Phase 7 runs 900 normal
inputs. Phase 8 runs 5,400 inputs through 18 overload cycles without
resetting the scene or graph between cycles. Every 900th input logs
tracked renderer and graph bytes and cumulative transition counts.
The parser verifies these six checkpoints against initial allocations
and expects three complete recoveries per checkpoint interval.

The [CSV](ps5-v16-hangar.csv) reports times in microseconds. Delay zero
selects adaptive timing. REAL timing runs from producer start to
VideoOut confirmation of the source. First timing ends at its preceding
midpoint or the source itself in Direct. Neither measures controller
or panel latency. Late uses 25.025 ms in X2 and 41.708 ms in Direct.
The real_late column applies the same 41.708 ms threshold between
successive source flips in both modes. Each phase excludes its seed
flip and includes the first interval after priming.

## PS5 Slim 13.60

Rates cover each entire phase, including the normal portions of the
overload cycles. Direct and MID are counts. Timing columns use milliseconds.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | REAL p95 | First p95 | Late REAL |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.920 | 59.840 | 0 | 300 | 42.515 | 25.831 | 1/300 |
| 2 | Normal | Integrated | 29.920 | 59.840 | 0 | 300 | 42.329 | 25.644 | 1/300 |
| 3 | Isolated | Fixed | 26.601 | 53.201 | 0 | 300 | 59.132 | 42.447 | 76/300 |
| 4 | Isolated | Integrated | 26.601 | 53.201 | 0 | 300 | 59.685 | 43.002 | 76/300 |
| 5 | Sustained | Fixed | 24.958 | 49.915 | 0 | 600 | 59.152 | 42.469 | 241/600 |
| 6 | Sustained | Integrated | 29.168 | 45.696 | 260 | 340 | 49.316 | 42.247 | 33/600 |
| 7 | Normal | Integrated | 29.953 | 59.907 | 0 | 900 | 42.321 | 25.637 | 1/900 |
| 8 | Sustained | Integrated | 29.412 | 46.078 | 2340 | 3060 | 42.946 | 33.233 | 205/5400 |

The integrated policy stayed in X2 under normal load and isolated
spikes. The isolated workload reached the 7 ms floor and the 1.5 ms
margin limit without reducing long source intervals. In the paired
600-input overload comparison, long source intervals fell by 86.3%
and REAL p95 fell by 9.836 ms. Skipping midpoints reduced total
throughput by 4.219 flips/s. The longest flip interval increased from
33.385 to 50.060 ms. Keep the profile opt-in. The fixed-order pairs
cannot isolate individual policy effects or establish perceived smoothness.

Phase 7 delivered 900 REAL and 900 MID flips in 30.046684 seconds.
Phase 8 ran for 183.600089 seconds with 18 Direct entries and 18 X2
returns. The first occurred at inputs 62 and 192 respectively. The
phase recorded 205 long source intervals (3.80%), MID work p95 of
7.127 ms and an X2 offset median of 7.7 ms. There was no matched
5,400-input fixed run. Use phases 5 and 6 for the paired comparison.

At inputs 900, 1,800, 2,700, 3,600, 4,500 and 5,400, cumulative returns
matched entries at 3, 6, 9, 12, 15 and 18. Each reading and every
phase boundary reported 661,701,080 renderer bytes and 156,481,856
graph bytes. Including 20 MiB shared input, 30 MiB display storage and
the 16-byte probe gives 830.28 MiB tracked. This excludes CPU data,
driver internals and other overhead. The samples cannot rule out
transient growth or establish physical residency.

All phases had zero holds, blocked slots and timestamp fallbacks.
Every timed REAL changed the sampled grid and every MID passed the
distinctness check. Final signatures matched within each pair. These
checks do not measure visual quality. Including seeds, the three slots
confirmed 5,017 / 5,016 / 5,016 flips with 15,048 retirements and a
final blank. Normal exit and restoration of the original Hangar image
by SHA-256 were verified.
