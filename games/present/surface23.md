# Surface Labs 21–23 — Vulkan adapter and cooperative capture

One PS5 title runs all three stages with three 1080p SDR slots and
the private LSFG 4.0 Flow 33 graph. The [CSV](ps5-v23-capture.csv)
contains all phases, including the 120-pair warm-up.

## Lab 21 — Vulkan buffer adapter

Phases 0–2 use Sponza. The [adapter](../../include/openframe/generation_vulkan.h)
checks the local device, buffer capacities, BGRA8 sRGB format, pitch,
readiness, session, sequence and handle aliasing before recording.
The adapter borrows descriptors. Submission, memory visibility and
display ownership remain with the application. See the
[integration guide](../../docs/adapter.md#vulkan-buffer-adapter).

## Lab 22 — Independent game source

Phases 3–6 switch to [Drift Gate](../drift-gate/live.c). Its C99 game
and renderer have no OpenFrame or Vulkan dependency. The standalone
host executable and the PS5 title link the same source. A scripted
driver supplies controls. Deterministic timestamps advance simulation
at 30 Hz. The host and PS5 final real grids matched at tick 300
(`559a76e2`) and 600 (`99b2b76a`) for both scheduling policies.

Isolated and sustained loads add **synthetic** publication delays to
26 ms as in [Lab 17](surface17.md). In sustained load the source had
241 late intervals with fixed timing and five with adaptive timing.
Direct skipped 260 interpolations and recovered twice. Isolated
delays caused 76 late source intervals with either policy.

## Lab 23 — Real-time capture

Phase 7 uses the monotonic process clock and no injected delay. The
presenter requests frames on its producer thread. Each callback copies
the application's final BGRA8 surface into a free shared slot. After
the CPU writes are flushed, Vulkan consumes the imported buffer. Two
slots alternate and the previous source stays available until the
last GPU read. Sponza remains allocated but does not draw Drift Gate.
The renderer memory column tracks Sponza allocations and excludes
the game's CPU buffers and the rest of the process.

The game advanced 900 ticks over 30.023891 seconds between the first
and last capture. All 901 real grids including the seed matched their
published sources. A 48-point grid can repeat in pixel art. It changed
in 593 of 900 intervals. All 900 midpoint grids differed from both
inputs and their simple average. The PS5 confirmed 1,800 flips after
the seed in 30.046682 seconds with one late interval. The run ended
with confirmed blanking and process exit.

Across Labs 22 and 23 all 2,705 real source grids matched. The check
compares a sampled hash before the display overlay. It cannot establish
full pixel equality or visual quality. Capture is cooperative and runs
within the same PS5 process. No other title was read or modified.

## PS5 measurements

Times in the table are p95 milliseconds from producer start to the
confirmed real flip and the first output (MID in X2, REAL in Direct).
Late REAL counts source flip intervals exceeding 41.708 ms. These are
presentation timings, excluding controller and panel latency.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | Seeds | REAL p95 | First p95 | Late REAL |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.970 | 59.940 | 0 | 300 | 1 | 42.519 | 25.836 | 0/300 |
| 2 | Normal | Adaptive | 29.920 | 59.840 | 0 | 300 | 1 | 35.506 | 18.822 | 1/300 |
| 3 | Isolated | Fixed | 26.601 | 53.201 | 0 | 300 | 1 | 59.132 | 42.449 | 76/300 |
| 4 | Isolated | Adaptive | 26.601 | 53.201 | 0 | 300 | 1 | 59.697 | 43.009 | 76/300 |
| 5 | Sustained | Fixed | 24.958 | 49.915 | 0 | 600 | 1 | 59.134 | 42.456 | 241/600 |
| 6 | Sustained | Adaptive | 29.846 | 46.758 | 260 | 340 | 3 | 38.928 | 33.170 | 5/600 |
| 7 | Normal | Adaptive | 29.953 | 59.907 | 0 | 900 | 1 | 34.029 | 17.344 | 1/900 |

## Reproduction

Run the standalone game from the repository root. It reports reference
signatures to stderr. On a little-endian host, optionally pipe its raw
BGRA frames to a player instead of storing them.

```sh
cc -std=c99 -O2 games/drift-gate/{game,live,replay}.c -o drift-replay
./drift-replay
./drift-replay --bgra | ffplay -f rawvideo -pixel_format bgra -video_size 1920x1080 -framerate 30 -
```

For GPU checks use the [Sponza prerequisites](surface17.md#reproduction)
and a fresh output directory. The optional Hangar slot override uses
the existing title identity. Verify an idle console and backup, check
the installation by reading it back, capture the automatic run, then
confirm exit before restoring and verifying the original image. Keep
private assets, generated headers, packages and raw logs local.

```sh
cmake -P cmake/check.cmake
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench23
OF_SURFACE23=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab23 < viewer.log > lab23.csv
```
