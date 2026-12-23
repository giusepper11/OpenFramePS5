# Lab 74 · Fixed Flow 33 at 1080p SDR on PS5

This comparison uses the [Lab 73 renderer](surface73.md) with LSFG 4.0
X2 at phase 0.5. The SDK accepts only Flow 33. It selects a graph by
resolution and color mode at setup. There is no adaptive flow selection.
The changes below apply only to 1920×1080 SDR.

## GPU work

The real list originally reused the same temporary images across independent
motion chains. The scheduler correctly serialized those conflicting writes.
The new manifest gives B, C and D separate scratch images and lets FH reuse
B's temporaries. All 301 dispatches per pair, shader binaries, group sizes,
precision, output bindings and the producers of every read are preserved.
The host test traces each input back to its producing pass and binding.
Only internal linear images move to 4 KiB alignment. This reduces waste
for small pyramid levels. Surface and allocation requirements are unchanged.

At each internal layer boundary the recorder keeps CS_PARTIAL_FLUSH and
requests GLV and GL1 invalidation with GFX10 ACQUIRE_MEM. Both list entries
retain the original fence. This follows the compute dependency pattern in
Mesa 1ba9874f, src/amd/vulkan/radv_cs.c and src/amd/common/ac_cmdbuf_cp.c.
The host stream check covers both graph states, layer ordering, flushes
and dispatch descriptors.

| Per generated pair | Reference | Acquire only | Split scratch + acquire |
| --- | ---: | ---: | ---: |
| Dispatches | 301 | 301 | 301 |
| Layer flushes | 247 | 247 | 107 |
| Full fences | 247 | 2 | 2 |
| Local acquires | 0 | 245 | 105 |
| Recorder words excluding timestamps | 19141 | 16936 | 15536 |

## Hardware results

Two successful PS5 launches compared two successive candidates. Each launch
ran reference, candidate, reference, candidate with fresh sessions and
120 timed pairs per window. The first launch isolated the synchronization
change, reducing mean generation from 4.710137 to 4.365951 ms (7.31%).
The second image initially returned 0x80940033 before process startup.
A single retry after idle verification ran to normal exit.

The final comparison below pools raw observations from the second launch.
Each variant has 240 GPU samples and 480 display intervals. All display
timestamps came from VideoOut. The first history seed is separate.
No power or clock settings were changed. The first pair in each window
is included. No explicit cache warmup was performed.

| Metric | Reference | Optimized |
| --- | ---: | ---: |
| GPU generation, window means (ms) | 4.708690 / 4.706845 | 2.708603 / 2.708147 |
| GPU generation, mean (ms) | 4.707768 | 2.708375 |
| GPU generation, p95 / max (ms) | 4.722920 / 4.732160 | 2.716400 / 2.723800 |
| Real list, mean (ms) | 4.481789 | 2.482602 |
| Added list, mean (ms) | 0.225979 | 0.225773 |
| Seed, first / second window (ms) | 4.483440 / 4.493160 | 2.474720 / 2.478280 |
| Source / confirmed display FPS | 29.970 / 59.940 | 29.970 / 59.940 |
| Flip interval p95 / max (ms) | 16.689 / 16.764 | 16.689 / 16.704 |
| Intervals above 25 ms | 0 | 0 |
| SDK / tracked peak (MiB) | 24 / 54 | 14 / 44 |
| New runtime allocations after initialization | 0 | 0 |

Mean generation fell by 42.47%. Each optimized window confirmed 120
midpoints between 121 real frames. Each session exercised a gap and bypass
before timing. The measured rate is vsync-paced and includes no game workload.

After the first two windows the client confirmed a blank flip and replayed
both variants outside the timing measurements. All 120 ramp, HUD and motion
frames and 16 additional color, checkerboard, occlusion and cut frames
matched by 64-bit rolling fingerprint over the full tiled midpoint,
including cleared padding. This checks equivalence to the original algorithm
on these inputs. It does not establish absolute image quality or performance
on other profiles, games or extended sessions.

## Reproduce locally

Use the Lab 73 prerequisites. The comparison flag adds a reference graph
and a private test switch to the diagnostic build only. Keep the image and
log private. Capture the entire run as it happens because the console log
buffer can wrap during replay. Expect a blank display during readback.

```sh
OF_NATIVE_LAB=73 OF_COMPARE74=1 bash games/present/package.sh "$PS5_VULKAN" "$OUT/lab74"
python3 -B games/present/native_graph/test_resize50.py
bash games/present/native_graph/test_barriers.sh "$PARALLEL_1080_PACK" "$SDR_2160_PACK"
python3 -B games/present/test_analyze74.py
python3 -B games/present/analyze74.py "$RUN_LOG"
```

For the host stream test preserve profile1080/parallel.ngp and
profile2160/sdr.ngp from the private convert55.sh build directory.
The normal SDK needs no comparison flag or external pack at runtime.
