# Surface Lab 18 — Standalone X2 scheduling

The [public header](../../include/openframe/pacing.h) lets an adapter
own one scheduler per stream. See the [integration guide](../../docs/adapter.md#optional-x2-pacing)
for reset, source decisions and midpoint timing. The scheduler requires
no GPU resources. Sponza still uses the lab presenter and the private
LSFG 4.0 Flow 33 graph to generate and present frames.

## PS5 results

This run repeats the [Lab 17 protocol](surface17.md#protocol) with
three 1080p SDR slots and two Vulkan devices. Phase 0 warms up for 120
pairs. Isolated and sustained loads use **synthetic** publication delays
to 26 ms. The source renderer does no extra GPU work for these delays.

The [CSV](ps5-v18-sponza.csv) reports microseconds. The table shows p95
in milliseconds from producer start to the confirmed source flip (REAL)
or the first output for that input (MID in X2, REAL in Direct). Late
REAL counts source flip intervals above 41.708 ms. These measurements
exclude controller and display panel latency.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | REAL p95 | First p95 | Late REAL |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.970 | 59.940 | 0 | 300 | 42.516 | 25.831 | 0/300 |
| 2 | Normal | Adaptive | 29.970 | 59.940 | 0 | 300 | 34.941 | 18.256 | 0/300 |
| 3 | Isolated | Fixed | 26.640 | 53.280 | 0 | 300 | 59.147 | 42.450 | 75/300 |
| 4 | Isolated | Adaptive | 26.601 | 53.201 | 0 | 300 | 59.667 | 42.984 | 76/300 |
| 5 | Sustained | Fixed | 24.975 | 49.950 | 0 | 600 | 59.171 | 42.488 | 240/600 |
| 6 | Sustained | Adaptive | 29.895 | 46.836 | 260 | 340 | 38.484 | 33.159 | 3/600 |
| 7 | Normal | Adaptive | 29.970 | 59.940 | 0 | 900 | 34.037 | 17.353 | 0/900 |

Under normal load the adaptive offset reduced first-output p95 by
7.575 ms in the paired phases. Isolated delays still caused late
intervals. Under sustained delays Direct reduced late source intervals
from 240 to 3 while skipping 260 interpolations. Output fell from
49.950 to 46.836 flips/s as source throughput rose to 29.895/s.

As in Lab 17, Direct started at input 62 and X2 resumed at 192 in
the first overload cycle. Both cycles recovered. Lab 17 recorded two
late source intervals in this phase. One run per version cannot
establish a performance difference. The final 900 normal inputs
produced 900 midpoints and 900 source flips without a late interval.
The console confirmed blanking and process exit.

## Reproduction

Use the [Lab 17 prerequisites](surface17.md#reproduction) and Sponza
assets. The optional Hangar slot override reuses that title identity.
Only replace an idle title after verifying its backup. Read back the
installed image, capture the automatic run, confirm exit and verify the
restored image against the backup. Keep private inputs and binaries local.

```sh
cmake -P cmake/check.cmake
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench18
OF_SURFACE18=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab18 < viewer.log > lab18.csv
```

The synthetic C test drives two independent streams through 5,400 inputs.
The host Vulkan test checks import and midpoint output separately.
Neither host check measures console timing.
