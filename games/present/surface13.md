# Surface Lab 13 — Direct fallback and X2 recovery

This opt-in benchmark compares continuous LSFG 4.0 X2 with automatic
switching on the same Hangar RT trajectory. Both use shadows and
reflections, two Vulkan devices, three 1080p SDR slots and the private
NGP1 graph (3840×2160 internally, flow 50). The graph stays allocated.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Select only surface 13
and use a fresh output directory.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench13
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE13=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab13 < viewer.log > lab13.csv
```

Host tests cover synthetic load, slot rotation, tags, source numbering
and log validation. The lavapipe check skips a midpoint, resumes on
adjacent sources and checks sampled pixels, then compares tiled output
against linear references. Keep packages, graph and raw logs private.
Verify a backup on an idle console and verify installation by readback.
Capture the automatic run without pad input. Circle aborts. Confirm exit,
then restore and verify the original Hangar image.

## Protocol

Each phase starts in X2. The fixed 7.5 ms offset from [Lab 12](surface12.md)
is the reference. After two consecutive producer times of at least 24 ms,
the automatic schedule skips the current midpoint and presents REAL
directly. Direct starts the next producer immediately after its REAL flip
and waits at least 23 ms after the previous flip before submitting another.
After 12 consecutive producer times at or below 18 ms, X2 resumes with
the last Direct source and the current input. These experimental thresholds
use producer wall time including synchronization. No workload schedule
is passed to the controller.

The last source remains available for interpolation across a transition.
Flip slots and tags advance only on actual presentations. The graph
detects the sequence gap when midpoint processing resumes. No HOLD
flips are requested. The first source after the seed starts immediately.

Phase 0 warms up. The three paired workloads use continuous X2 first
and automatic switching second. Repeat 0 is normal, 4 adds a second
complete render every fourth input and 300 adds one on ticks 61 through
180 of each 300-input cycle. The extra renders use the same tick and
destination. These bursts and sustained overloads are synthetic. Phase 7
repeats four cycles with switching enabled.

The [CSV](ps5-v13-hangar.csv) uses microseconds. Mode 2 is the starting
mode. Direct counts inputs presented without a midpoint. Enter and resume
are the first source IDs of each transition type. REAL timing measures
render start to confirmation of the source flip. First timing ends at
the midpoint in X2 and the source flip in Direct. Neither measures panel
or controller latency. Late uses 25.025 ms in X2 and 41.708 ms in Direct.
Use real_late for a common threshold of 41.708 ms between successive
REAL flips including the first interval from the seed.

## PS5 Slim 13.60

Rates cover entire phases including the normal portions of load cycles.
Direct and MID are counts. REAL p95 uses milliseconds.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | REAL p95 | Late REAL |
|---|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Normal | X2 | 29.920 | 59.840 | 0 | 300 | 42.523 | 1/300 |
| 2 | Normal | Auto | 29.920 | 59.840 | 0 | 300 | 42.522 | 1/300 |
| 3 | Isolated | X2 | 26.601 | 53.201 | 0 | 300 | 59.138 | 76/300 |
| 4 | Isolated | Auto | 26.601 | 53.201 | 0 | 300 | 59.140 | 76/300 |
| 5 | Sustained | X2 | 24.958 | 49.915 | 0 | 600 | 59.136 | 241/600 |
| 6 | Sustained | Auto | 29.003 | 45.438 | 260 | 340 | 49.439 | 40/600 |
| 7 | Sustained | Auto | 29.576 | 46.335 | 520 | 680 | 42.516 | 32/1200 |

No switches occurred under normal load or isolated spikes. In the
600-input comparison, automatic recovery entered Direct twice and
returned to X2 twice. The first transitions occurred at inputs 62
and 192. Long REAL intervals fell by 83.4% and REAL p95 fell by
9.697 ms. However, throughput dropped by 4.477 flips/s, the longest
flip interval rose from 33.380 to 50.056 ms and first-flip p95
increased from 42.452 to 49.374 ms. Direct skips a midpoint and
changes the producer start time. This comparison cannot separate
those contributions or establish improved perceived smoothness.

The longer automatic run completed four entries and four returns in
40.573865 s. Its late REAL fraction differed from phase 6, so the
short comparison should not be treated as a guaranteed improvement.
Keep automatic recovery experimental. The workload order was fixed
and the longer run had no matched continuous X2 control.

All phases completed without holds, blocked slots or timestamp fallbacks.
The sampled REAL grid changed on every transition and every MID passed
the distinctness test. Final signatures matched between paired runs.
These samples cannot establish visual quality. Tracked renderer and
graph allocations were unchanged at phase boundaries. Including seeds,
the three slots recorded 2,223 / 2,223 / 2,222 confirmations, 6,667
retirements and a final blank. The process exited normally and the
restored Hangar image matched the original backup by SHA-256.
