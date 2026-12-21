# Surface Lab 19 — GPU interpolation API

The Sponza presenter now uses the [C99 interpolation interface](../../include/openframe/interpolation.h)
to open the private LSFG 4.0 graph, record one midpoint per eligible
pair, confirm completion, reset history and close the backend. See the
[adapter guide](../../docs/adapter.md#optional-gpu-interpolation).
The interface has no Vulkan dependency. The lab backend still requires
the verified private graph, a single synchronous presenter and compatible
1080p SDR buffers. The application supplies the final color surfaces.

## PS5 results

This run repeats the [Lab 18 protocol](surface18.md) using Flow 33.
Isolated and sustained loads introduce **synthetic** delays in producer
publication. The [CSV](ps5-v19-sponza.csv) reports microseconds. The table
shows p95 milliseconds from producer start to the confirmed source flip
(REAL) and first output (MID in X2, REAL in Direct). Late REAL counts
source flip intervals above 41.708 ms. These are presentation timings,
excluding controller and panel latency.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | Completed MID | Seeds | REAL p95 | First p95 | Late REAL |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.970 | 59.940 | 0 | 300 | 1 | 42.509 | 25.825 | 0/300 |
| 2 | Normal | Adaptive | 29.970 | 59.940 | 0 | 300 | 1 | 34.946 | 18.267 | 0/300 |
| 3 | Isolated | Fixed | 26.640 | 53.280 | 0 | 300 | 1 | 59.131 | 42.450 | 75/300 |
| 4 | Isolated | Adaptive | 26.640 | 53.280 | 0 | 300 | 1 | 59.642 | 42.956 | 75/300 |
| 5 | Sustained | Fixed | 24.958 | 49.915 | 0 | 600 | 1 | 59.163 | 42.479 | 241/600 |
| 6 | Sustained | Adaptive | 29.870 | 46.797 | 260 | 340 | 3 | 38.519 | 33.159 | 4/600 |
| 7 | Normal | Adaptive | 29.970 | 59.940 | 0 | 900 | 1 | 34.043 | 17.358 | 0/900 |

Including 120 warm-up pairs, all 3,160 displayed midpoints had a
confirmed completion. The API counted ten successful first pairs after
history invalidation, one per phase and two more after Direct. Phase 6
entered Direct at input 62 and resumed X2 at 192 in the first cycle.
Both overload cycles recovered. Skipping 260 midpoints reduced total
flip rate while improving source throughput. Isolated delays still
caused 75 late source intervals with either policy.

Real and midpoint counts, Direct transitions, tracked allocations and
final sampled grid signatures matched Lab 18 in every phase. Grid
signatures cover sampled pixels only. One run per version cannot
establish equal performance or visual quality. The final 900 inputs
ran without a late interval. Blanking and process exit were confirmed.

## Reproduction

Use the [Lab 17 prerequisites](surface17.md#reproduction) with Sponza
assets and a fresh output directory. The slot override temporarily uses
the Hangar title identity. Verify an idle console and backup before
replacement, read back the installed image, capture the automatic run
and confirm exit before restoring and verifying the original image.
Keep binaries, generated headers, packs and raw logs private.

```sh
cmake -P cmake/check.cmake
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench19
OF_SURFACE19=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab19 < viewer.log > lab19.csv
```

The synthetic C test injects recording and completion failures. The
host Vulkan test verifies two history seeds across a skipped midpoint
and compares tiled output with a linear reference.
