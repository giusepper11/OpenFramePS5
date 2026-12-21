# Surface Lab 9 — Hangar RT load and memory

This private benchmark extends [Lab 8](surface8.md). It uses the same
animated ray-query scene, two logical Vulkan devices, three VideoOut
slots, 1080p SDR output and internal 4K LSFG 4.0 flow-50 graph.
One automatic run executes all phases in one process. Direct bypasses
midpoint execution while keeping the graph allocated.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and
[viewer prerequisites](viewers.md#reproduction). Leave all other surface
variants unset. Use a new output path.

```sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench9
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE9=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py < viewer.log > lab9.csv
```

The short lavapipe check runs Direct and X2 across a phase reset, exercises
the extra render, checks allocation counters, validates slot reuse and
compares visible tiled pixels against their linear references. The parser
tests use synthetic logs. Host timings are excluded from the PS5 results.

The package uses the Hangar title ID. Verify a backup before replacement
on an idle console, verify the installation by readback, and capture the
entire run continuously. Keep the private graph and generated package
local. Do not use the pad during measurement. Circle aborts the run.
Confirm normal exit, then restore and verify the original image.

## Protocol

Phase 0 warms up X2 with 120 pairs. Phases 1–4 repeat 300 source intervals
in Direct, X2, X2, Direct order. Phases 5–8 add a second complete render
and fence to every fourth, every second or every input. Both renders use
the same scene tick and destination. Only the last result is published.
This is a synthetic burst of work, so 25% more render calls does not mean
a uniform 25% increase in GPU time. Phase 9 uses 5,400 continuous X2 pairs
at normal load. Each phase starts with a fresh history seed excluded from
the timed count. The renderer and graph stay open across phases.

Direct targets one source frame per two refreshes. The presenter waits
until at least 23 ms after the preceding flip before submitting the next
Direct flip. X2 targets one flip per refresh. After priming, new inputs
are due 7.5 ms after the previous Direct flip or X2 midpoint flip. Input
production is gated by the confirmed flips. This measures displayed
throughput under a cadence cap, not uncapped render capacity.

Late intervals exceed 41.708 ms in Direct or 25.025 ms in X2. The separate
`over` count measures producer work above 33.367 ms. An input can miss a
display deadline below that duration because scheduling and presentation
also consume time. Render work includes GPU submission, fence wait and
handoff. MID work includes the GPU probe and fence. Age measures source
completion to the corresponding REAL flip. Percentiles are nearest rank
within a phase. Application flip confirmations do not measure panel
appearance or controller latency.

## PS5 Slim 13.60

The [per-phase CSV](ps5-v9-hangar.csv) contains the complete measured
sequence. Mode 0 means Direct, mode 2 means X2. Timing fields use
microseconds. The repeat field gives the period of an extra render
in source frames, with zero for normal load. The phase label and exit
hint in the diagnostic overlay were updated after this run and checked
by rebuilding the package and rerunning the host check.

### Allocation accounting

| Resource | Bytes | MiB |
|---|---:|---:|
| Hangar renderer | 661,701,080 | 631.05 |
| LSFG graph | 195,262,784 | 186.22 |
| GPU probe | 16 | <0.01 |
| Two shared inputs | 20,971,520 | 20 |
| Three display slots | 31,457,280 | 30 |
| Total tracked | 909,392,680 | 867.26 |

The renderer counts requested Vulkan allocations, subtracting released
texture staging. The graph counts live allocations in the consumer context
excluding the probe. Imported regions are counted once by capacity.
The renderer's tracked allocation peak was 661,701,080 bytes. These
figures exclude driver internals, allocator padding, CPU-side scene data,
code and other process overhead. They are not physical residency readings.

### Paired runs and load sweep

| Phase | Mode | Extra renders | Flips/s | Render p95 ms | MID p95 ms | REAL age p95 ms | Late / timed |
|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Direct | 0 | 29.970 | 16.883 | — | 12.238 | 0 / 300 |
| 2 | X2 | 0 | 59.840 | 16.837 | 8.238 | 28.914 | 1 / 600 |
| 3 | X2 | 0 | 59.840 | 16.930 | 8.229 | 28.896 | 1 / 600 |
| 4 | Direct | 0 | 29.970 | 16.806 | — | 12.213 | 0 / 300 |
| 5 | X2 | 75 | 53.201 | 32.551 | 8.230 | 31.819 | 76 / 600 |
| 6 | X2 | 150 | 47.888 | 32.853 | 8.232 | 31.909 | 151 / 600 |
| 7 | Direct | 300 | 20.002 | 33.817 | — | 15.319 | 299 / 300 |
| 8 | X2 | 300 | 39.827 | 33.744 | 8.231 | 31.956 | 300 / 600 |

The paired X2 minus Direct render p95 differences were −0.046 and
+0.124 ms. They disagree in sign. REAL age p95 increased by 16.676
and 16.683 ms. Both normal X2 runs sustained 29.920 source frames/s
versus 29.970 in Direct. At double rendering the rates were 19.914 and
20.002 respectively. All 300-interval phases ended with the same REAL
grid signature and all X2 runs of this length shared the same MID signature.

The first tested extra load already missed near-60 cadence. This brackets
the observed change between normal rendering and one extra render per four
inputs for this schedule. No precise continuous GPU load threshold follows
from these discrete bursts. Each stress level was sampled once.

### Sustained X2

Phase 9 delivered 5,400 REAL and 5,400 MID flips in 180.196691 seconds,
or 29.967 source frames/s and 59.935 flips/s. There were no holds, blocked
slots or timestamp fallbacks. One interval exceeded 25.025 ms. The interval
p95, p99 and maximum were 16.690, 16.696 and 33.371 ms. Render p95 was
16.907 ms, MID p95 was 8.227 ms and REAL age p95 was 28.852 ms.

Every REAL transition changed grid signature. Each MID differed from both
endpoints and their arithmetic mean on the 48-point grid. This is a sampled
check, not a visual quality assessment. The tracked renderer and graph
allocation totals were unchanged at the end of all ten phases. This cannot
exclude transient spikes or growth outside the tracked resources.

Including seeds, VideoOut confirmed 4,984 / 4,983 / 4,983 flips across
the three slots, 14,949 retirements and a final blank. Normal exit was
confirmed. The restored Hangar image matched the backup by SHA-256.
