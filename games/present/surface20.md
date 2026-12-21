# Surface Lab 20 — Unified frame generation

The [C99 stream](../../include/openframe/generation.h) tracks one source
from the pacing decision through confirmed display. X2 requires a GPU
completion, a midpoint flip and a real flip, in order. Direct requires
only the real flip. The last midpoint still needs confirmation even
when no further producer start is scheduled. The [adapter guide](../../docs/adapter.md#unified-frame-generation)
describes the calls, resource ownership and failure handling.

The test repeats the [Lab 19 Sponza protocol](surface19.md) with
three 1080p SDR slots, two Vulkan devices and the private LSFG 4.0
Flow 33 graph. The application supplies the final color surfaces,
submission and display synchronization. The public interface does
not include model assets or system-wide capture.

## PS5 results

The [phase data](ps5-v20-sponza.csv) reports microseconds. The table
shows p95 milliseconds from producer start to the confirmed real flip
and first output (midpoint in X2, real in Direct). Late REAL counts
intervals between source flips above 41.708 ms. These measurements
exclude controller and display panel latency. Isolated and sustained
loads use **synthetic** publication delays to 26 ms.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | Seeds | REAL p95 | First p95 | Late REAL |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.970 | 59.940 | 0 | 300 | 1 | 42.520 | 25.838 | 0/300 |
| 2 | Normal | Adaptive | 29.970 | 59.940 | 0 | 300 | 1 | 34.943 | 18.261 | 0/300 |
| 3 | Isolated | Fixed | 26.601 | 53.201 | 0 | 300 | 1 | 59.131 | 42.448 | 76/300 |
| 4 | Isolated | Adaptive | 26.601 | 53.201 | 0 | 300 | 1 | 59.673 | 42.989 | 76/300 |
| 5 | Sustained | Fixed | 24.958 | 49.915 | 0 | 600 | 1 | 59.134 | 42.451 | 241/600 |
| 6 | Sustained | Adaptive | 29.870 | 46.797 | 260 | 340 | 3 | 38.468 | 33.162 | 4/600 |
| 7 | Normal | Adaptive | 29.970 | 59.940 | 0 | 900 | 1 | 34.037 | 17.351 | 0/900 |

Including warm-up and excluding eight seed flips, the stream confirmed
3,420 real flips and 3,160 midpoint flips. Every midpoint had a matching
GPU completion. All eight phases finished ready for the next source.
The graph seeded once per phase and twice more after Direct recovery.
Phase counts, transitions, tracked allocations and final sampled grid
signatures matched Lab 19. This comparison does not establish full
pixel equality or performance equivalence.

Under sustained delays the adaptive policy skipped 260 interpolations,
reducing output from 49.915 to 46.797 flips/s while improving source
throughput. Late source intervals fell from 241 to 4. Isolated delays
still caused 76 late intervals in each policy. The 900 final inputs
produced 900 midpoints without a late interval. The console confirmed
blanking and process exit.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction) and keep
private artifacts outside the repository. The optional Hangar slot
override uses the Hangar title identity. Verify a backup on an idle
console, check the installed image by reading it back, capture the
automatic run and wait for exit before restoring the original image
and verifying its SHA-256.

```sh
cmake -P cmake/check.cmake
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench20
OF_SURFACE20=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab20 < viewer.log > lab20.csv
```

The synthetic C test exercises two overload cycles, invalid ordering,
failed submission and recovery with a new seed. The host Vulkan test
compares tiled and linear output and reseeds after a skipped midpoint.
The parser checks that each phase ends ready for the next source,
with display counters matching GPU completions and the Direct count.
