# Surface Lab 12 — Dynamic timing margin

This opt-in experiment adds a load-dependent ceiling and late-flip
feedback to [Lab 11](surface11.md). All three schedules run in the same
Hangar RT process using two Vulkan devices, three 1080p SDR display
slots and LSFG 4.0 X2 (NGP1, 3840×2160 internally, flow 50).
The controller changes only the producer start time.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Set only surface 12.
Use a fresh output directory and keep the pack, package and logs private.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench12
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE12=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab12 < viewer.log > lab12.csv
```

The host tests use synthetic scheduling inputs and logs. The short
lavapipe run checks frame import and pixel comparisons. On an idle
console verify the Hangar backup and read back the installed package
before launch. Capture the full run without pad input. Circle aborts.
Confirm exit before restoring and verifying the original image.

## Timing decisions

The Lab 11 predictor tracks eight paired render and midpoint durations.
Lab 12 limits the requested offset after MID to 7.7 ms whenever that
window contains at least 20 ms of combined work. Otherwise the ceiling
is 16 ms. Both limits are experimental.

Each scheduling decision checks the preceding REAL and current MID
intervals. If either exceeds 25.025 ms, the next ceiling falls to
7.5 ms and the controller adds 0.5 ms to its margin, up to 1.5 ms.
It subtracts the margin from the ceiling, respecting the 7 ms floor.
Every 60 consecutive stable decisions release 0.125 ms. At most one
event is counted per decision. The initial MID after the seed cannot
trigger a penalty. The last pair has no next input to schedule.
Consequently the feedback count can differ from the late interval count.

Each phase starts fresh. After a 120-pair warm-up, each workload runs
once in fixed, Lab 11 and Lab 12 order. Fixed timing uses 7.5 ms except
for shadows alone (14 ms). Lighting 3 uses shadows and reflections,
1 uses shadows only and 4 alternates those profiles every 60 ticks.
Burst repeats the complete render every fourth tick with both effects.
Alternation and bursts are synthetic. Phase 13 uses both effects for
1,800 pairs. No workload changes are announced to the controller.

The [CSV](ps5-v12-hangar.csv) uses microseconds. Delay zero selects
feedback, enabled one selects Lab 12. Low, median and high describe
scheduled offsets. Misses counts feedback events, maximum and margin
give peak and final extra margin. REAL timing runs from producer start
to confirmation of the corresponding source flip. First timing ends
at its preceding midpoint flip. Neither measures controller or panel
latency.

## PS5 Slim 13.60

Offset is the median scheduled delay. All timing columns use milliseconds.
Both means shadows and reflections. Burst also uses both effects.

| Phase | Lighting/load | Timing | Offset | Flips/s | REAL p50 | REAL p95 | REAL p99 | Late |
|---|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Both | Fixed | 7.5 | 59.878 | 42.443 | 42.520 | 42.540 | 1/960 |
| 2 | Both | Lab 11 | 8.574 | 59.200 | 41.387 | 42.669 | 57.102 | 12/960 |
| 3 | Both | Lab 12 | 7.7 | 59.878 | 42.245 | 42.537 | 42.946 | 1/960 |
| 4 | Shadows | Fixed | 14 | 59.815 | 35.943 | 36.015 | 36.035 | 1/480 |
| 5 | Shadows | Lab 11 | 16 | 59.815 | 33.945 | 36.945 | 41.943 | 1/480 |
| 6 | Shadows | Lab 12 | 16 | 59.815 | 33.945 | 40.241 | 42.254 | 1/480 |
| 7 | Alternating | Fixed | 7.5 | 59.878 | 42.442 | 42.515 | 42.532 | 1/960 |
| 8 | Alternating | Lab 11 | 10.079 | 59.383 | 40.081 | 42.617 | 50.627 | 9/960 |
| 9 | Alternating | Lab 12 | 7.7 | 59.629 | 42.243 | 43.017 | 49.376 | 5/960 |
| 10 | Burst | Fixed | 7.5 | 53.182 | 42.444 | 59.133 | 59.187 | 61/480 |
| 11 | Burst | Lab 11 | 7 | 53.182 | 42.954 | 59.667 | 59.720 | 61/480 |
| 12 | Burst | Lab 12 | 7 | 53.182 | 42.954 | 59.666 | 59.707 | 61/480 |
| 13 | Both | Lab 12 | 7.7 | 59.923 | 42.244 | 42.536 | 42.641 | 1/3600 |

With both effects, Lab 12 matched fixed cadence and reduced median
REAL time by 0.198 ms relative to fixed. The additional margin stayed
at zero in phases 3 and 13. The preventive ceiling was active, so the
improvement over Lab 11 cannot be attributed to late-flip feedback.
The sustained run confirmed 1,800 REAL and 1,800 MID flips in 60.076679 s.
First-flip p95 was 25.853 ms and MID work p95 was 8.232 ms.

Alternating lighting triggered three feedback events with a peak margin
of 1.250 ms and a final margin of 1.125 ms. Fixed timing still had fewer
late intervals. In the burst phase the margin saturated at 1.5 ms after
repeated misses. All 239 offsets were already at the 7 ms floor and
throughput did not improve. With shadows alone, the median improved
by 1.998 ms over fixed but p95 increased by 4.226 ms including ramp-up.
Keep fixed timing as the reference. Each workload used one fixed-order
comparison. The experiment does not isolate order effects or independently
measure the contribution of each controller change.

All phases had zero holds, blocked slots and timestamp fallbacks.
Tracked renderer and graph allocations stayed constant at phase boundaries.
Every timed REAL changed the sampled grid and every MID passed the
distinctness check. Final REAL and MID grid signatures matched within
each comparison. This does not establish full image equivalence.
Including seeds, the slots recorded 4,165 / 4,165 / 4,164 confirmations,
12,493 retirements and a final blank. Normal exit and restoration of the
original Hangar image by SHA-256 were verified.
