# Surface Lab 6 — Avenue 3D

## 6B — Direct input

Set `LAB6_IMPORT=1` with the build command below to stage build 6B.
It uses the same producer protocol and writes `surface6b-producer.txt`.
Keep the two variants separate during a run. The viewer imports the
two pixel regions after the 16 KiB header as coherent, host-visible
Vulkan storage buffers. The consumer opens the backing object read-only.
Both imports must succeed before replacing local history. The log reports
`input=import` on success or `input=copy` with an error line on fallback.
The producer may reuse a slot only after the viewer finishes the previous
MID read and requests the next frame. No Vulkan handles cross processes.
Only the viewer's full-frame CPU copy is removed. The renderer, signature
checks, GPU conversion, graph and presentation still perform work.

With the [private viewer prerequisites](../lsfg4.md#private-reproduction)
and a single software Vulkan ICD, run
`bash games/present/lab6/check_import.sh "$SCENE_BIN"` on Linux.
This short test checks rejected misalignment, slot reuse, three synthetic
REAL frames and two LSFG MID frames. It checks all visible tiled pixels
against the CPU scene or linear graph result and compares the five linear
frames byte for byte across both routes and both input modes. All four
cases matched on lavapipe. The long transport checks below use CPU targets.

### PS5 Slim 13.60 — 2026-12-21

One run selected named shared memory (route 5), `input=import` and
`import_error_line=0`. The CPU producer published 1,801 frames including
the seed and confirmed release. The viewer completed normally with a
confirmed blank. The original Hangar image was restored and hash-checked.

| Metric | 6B |
|---|---:|
| Timed REAL / MID / HOLD | 1,800 / 1,800 / 0 |
| Confirmed flips per second over 60.076685 s | 59.923 |
| Intervals over 25.025 ms | 1 |
| MID p50 / p95 / p99 (ms) | 8.158 / 8.266 / 8.283 |
| Producer drawing p95 (ms) | 2.076 |
| Request to ready p95 (ms) | 2.210 |
| Request to MID / REAL flip p95 (ms) | 25.828 / 42.512 |
| Blocked slots / late producer frames | 0 / 0 |

The sampled grid distinguished 1,797 of 1,800 MIDs from both endpoints
and their mean. Three remain unclassified. The final REAL and MID
signatures were `c4cec635` and `d64e2400`. The timed flip count, duration
and distinct count matched 6A. These single runs establish no speedup.
The test covers a CPU producer and one Vulkan consumer. It does not
establish sharing of device-local GPU allocations or panel output.

## 6A — Copied input baseline

Private cooperative experiment for the OpenFramePS5 Present Lab tree. The independent CPU producer draws a synthetic city of extruded buildings with perspective side walls, window strips, a moving ground plane and a travelling camera. Each frame is rendered on demand at 1920×1080 BGRA8 SDR. No recording, game resources or third-party process memory are used. The Hangar package provides the Vulkan viewer framework only. This workload does not test contention between two GPU renderers.

## Reproduction

From the project root, with Python 3, Linux, a C99 compiler and an unused output directory outside the repository, run:

    bash games/present/lab6/lab6.sh "$PWD" /tmp/avenue-run

The command copies the current private viewer sources, prepares the variant in the copy, builds both host processes and compares all pixels for 1,801 frames on each transport route. To test the sampling grid independently:

    cc -std=c99 -O2 -I/tmp/avenue-run/tree/games/present games/present/lab6/grid.c -o /tmp/avenue-run/grid
    /tmp/avenue-run/grid

For a private console build use LAB6_CONSOLE=1 with absolute PS5_PAYLOAD_SDK, PS5_VULKAN, OF_NGP_KIT, SCENE_BIN and CREDITS_DIR paths as in the Present Lab 5 and Hangar documentation. Use a fresh directory. The script only builds. Never distribute the private graph or package. The experiment reuses the Hangar title ID. Keep a verified backup and restore it afterwards. Use an idle console with the cooperating producer started before the viewer. Preserve any prior surface6-producer.txt report before repeating. Only synthetic content belongs in these mappings. Route 5 uses POSIX shared memory and route 6 is a file fallback tested on Linux. Control messages use unauthenticated loopback. No GPU handles cross processes. The producer owns two 10 MiB slots with a 16 KiB control page. The viewer copies the visible 8,294,400 bytes into local history for each input and owns three 10 MiB presentation slots. These capacities exclude graph memory, driver allocations and working sets.

## Timing and interpretation

The first real flip seeds history. Over the next 1,800 source intervals the viewer requests a new input after each MID, scheduled 7.5 ms from its confirmed flip, with a separate initial request after priming. The source is gated by presentation. Initial startup and shutdown are outside the timed interval. Source CPU times cover the drawing function. The request-to-ready measurement includes communication, drawing, transfer, checks and flush. MID time covers the synchronous renderer including the GPU probe and fence wait. It is not a shader-only timestamp. Request-to-MID uses the request for the later endpoint B. Flip times are application-side VideoOut confirmations, not controller-to-panel measurements. Percentiles are nearest rank. Late means over 25.025 ms. Do not add or subtract independent percentiles to estimate individual costs.

The single Slim 13.60 run completed 3,600 timed flips in 60.076685 s. 1,797 of 1,800 MID grid checks differed from both endpoints and their arithmetic mean. The other three remain unclassified. The independent host comparison found 15 unchanged grid signatures for consecutive real frames and zero identical full images. This test does not validate every MID pixel. The original Hangar image was restored and verified. The private workspace used the working-tree Present Lab sources at HEAD 50c435c with local changes. The standalone files require those sources.
