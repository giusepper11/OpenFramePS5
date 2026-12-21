# Surface Lab 14 — LSFG 4.0 flow scale

This private benchmark keeps the Hangar RT source, shadows, reflections,
two Vulkan devices, internal 3840×2160 graph dimensions, three 1080p SDR
slots and X2 presentation fixed. It varies the flow scale independently
of output resolution. Direct fallback is disabled.

## Reproduction

Follow the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Keep the verified
flow-50 pack in place. Retain the kit's work/ngs and work/spv directories,
data manifests and tools/ngpack.py. Select only surface 14 and use a
fresh output directory. Keep packs, headers, binaries and logs private.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench14
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE14=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab14 < viewer.log > lab14.csv
```

The build generates the two smaller packs in the output directory.
The importer checks each pack and manifest by SHA-256 and checks the
shared inventory of 32 SPIR-V modules. Flow 50 uses 256 images and
666 dispatch records over both states. Each smaller graph uses 231
images and 602 records. Only one graph is open at a time. After all
work completes, a scale change retires the previous graph before
rebuilding its resources. Switching cost is outside timed phases.

The short lavapipe check exercises 50 → 33 → 25 → 50, compares visible
tiled pixels with linear output and checks replay signatures and tracked
allocations. Parser tests use synthetic logs. Verify a backup on an idle
console and verify installation by readback. Capture the full run without
pad input. Circle aborts. Confirm exit before restoring and verifying the
original Hangar image.

## Protocol

Each scale runs 60 warm-up pairs, two 240-pair normal workloads at
7.5 and 10.5 ms producer offsets, 240 pairs with isolated spikes and
300 pairs with sustained overload. Both stress tests use 7.5 ms. As in
[Lab 13](surface13.md), repeat 4 adds a second complete render every
fourth tick. Repeat 300 doubles rendering for ticks 61 through 180.
The loads are synthetic. A 900-pair Flow 25 run at 10.5 ms and a return
to Flow 50 at 7.5 ms follow. Every phase resets history and excludes
the seed flip. Timed counts include the first interval after priming.

The [CSV](ps5-v14-hangar.csv) uses microseconds. MID work covers
recording, graph execution, conversions, output probe and fence wait.
REAL and first measure render start to VideoOut confirmation of the
source or preceding midpoint. Neither measures controller or panel
latency. Late intervals exceed 25.025 ms. Graph bytes cover tracked
Vulkan allocations and exclude driver overhead and the output probe.

## PS5 Slim 13.60

Offsets and p95 timings are in milliseconds. Flips/s includes both
source and generated frames. The table omits the three warm-ups.

| Phase | Flow | Load | Offset | Flips/s | MID p95 | REAL p95 | First p95 | Late |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | 50 | Normal | 7.5 | 59.815 | 8.246 | 42.510 | 25.824 | 1/480 |
| 2 | 50 | Normal | 10.5 | 43.859 | 8.239 | 56.192 | 39.512 | 176/480 |
| 3 | 50 | Isolated | 7.5 | 53.182 | 8.244 | 59.128 | 42.447 | 61/480 |
| 4 | 50 | Sustained | 7.5 | 49.812 | 8.240 | 59.159 | 42.475 | 121/600 |
| 6 | 33 | Normal | 7.5 | 59.815 | 7.126 | 42.526 | 25.842 | 1/480 |
| 7 | 33 | Normal | 10.5 | 47.793 | 7.135 | 56.199 | 39.517 | 122/480 |
| 8 | 33 | Isolated | 7.5 | 53.182 | 7.123 | 59.128 | 42.446 | 61/480 |
| 9 | 33 | Sustained | 7.5 | 49.881 | 7.125 | 59.159 | 42.475 | 121/600 |
| 11 | 25 | Normal | 7.5 | 59.815 | 7.059 | 42.516 | 25.832 | 1/480 |
| 12 | 25 | Normal | 10.5 | 52.791 | 7.066 | 56.181 | 39.497 | 65/480 |
| 13 | 25 | Isolated | 7.5 | 53.182 | 7.059 | 59.138 | 42.457 | 61/480 |
| 14 | 25 | Sustained | 7.5 | 49.881 | 7.061 | 59.148 | 42.464 | 121/600 |
| 15 | 25 | Normal | 10.5 | 53.306 | 7.062 | 56.156 | 39.471 | 224/1800 |
| 16 | 50 | Normal | 7.5 | 59.815 | 8.227 | 42.518 | 25.835 | 1/480 |

At 7.5 ms under normal load, Flow 33 and 25 reduced MID p95 by 13.6%
and 14.4% relative to Flow 50. Graph allocations were 186.22 MiB at
50, 149.23 MiB at 33 and 143.75 MiB at 25. Flow 25 saved 42.47 MiB
relative to 50. These savings did not improve normal cadence or reduce
late counts in either synthetic overload. During sustained overload
the producer alone took 32.875 ms at p95 in phase 14.

At 10.5 ms the smaller graphs reduced late counts, but even Flow 25
missed 224 of 1,800 intervals in the longer run. Keep 7.5 ms as the
timing reference. The fixed order and single run per stress condition
limit comparisons. No scale was selected as a visual quality default.

All phases reported zero holds, blocked slots and timestamp fallbacks.
Every timed REAL changed its sampled grid and every MID passed the
distinctness check. Matching trajectories produced matching final
REAL signatures. MID signatures differed across scales, and the final
Flow 50 replay reproduced its original signature and allocation size.
These samples do not measure motion artifacts or perceived quality.
Including seeds, the slots confirmed 2,926 / 2,926 / 2,925 flips with
8,776 retirements and a final blank. Normal exit and restoration of the
original Hangar image by SHA-256 were verified.
