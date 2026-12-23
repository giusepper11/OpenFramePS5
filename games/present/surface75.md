# Lab 75 · Flow 33 and Flow 50 at 1080p SDR

The 0.3 AGC SDK accepts Flow 50 in a fixed 1920×1080 SDR profile. Use
the same flow in the query and initialization. Reopen to switch flows.
The flexible entry point retains Flow 33. Both modes use the [Lab 74](surface74.md)
independent motion scratch images, 4 KiB internal alignment and local
cache acquires. The application supplies three tiled RGBA8 surfaces.
No dynamic scaling or flow changes occur within a session.

| Host graph check | Flow 33 | Flow 50 |
| --- | ---: | ---: |
| Motion pyramid base | 633×356 | 960×540 |
| Dispatches per generated pair | 301 | 333 |
| Layer flushes | 107 | 119 |
| Full fences | 2 | 2 |
| Recorder words excluding timestamps | 15536 | 17192 |

The generator resizes each pinned flow's own manifest and checks the final
pack digest. The host tests trace scratch reads to the original producing
pass and binding, verify dispatch order and exercise both states.

## PS5 measurements

One successful launch alternated 33, 50, 33, 50. Each window used the
[Lab 73](surface73.md) synthetic ramp, HUD and moving strip for 120 pairs.
Sessions reopened and exercised a sequence gap before each window. There
was no explicit cache warmup. All pairs are included. The additional
history seed is reported separately. Each variant has 240 GPU spans and
480 confirmed flip intervals. Percentiles use pooled nearest ranks.

| Metric | Flow 33 | Flow 50 |
| --- | ---: | ---: |
| Mean generation by window (ms) | 2.707620 / 2.708382 | 3.381593 / 3.380374 |
| Mean real / added GPU list (ms) | 2.482277 / 0.225724 | 3.151195 / 0.229789 |
| Generation mean (ms) | 2.708001 | 3.380984 |
| Generation p95 / max (ms) | 2.716800 / 2.724960 | 3.391600 / 3.398560 |
| Seed per window (ms) | 2.472760 / 2.479240 | 3.141080 / 3.140360 |
| Source / confirmed FPS | 29.970 / 59.940 | 29.970 / 59.940 |
| Flip interval p95 / max (ms) | 16.690 / 16.702 | 16.689 / 16.699 |
| Intervals over 25 ms / host clock substitutions | 0 / 0 | 0 / 0 |
| Generated / displayed midpoints | 240 / 240 | 240 / 240 |
| SDK fixed / work / commands (MiB) | 2 / 10 / 2 | 2 / 16 / 2 |
| SDK plus three 10 MiB display surfaces (MiB) | 44 | 50 |
| SDK allocations at open / additional during generation | 3 / 0 | 3 / 0 |

Flow 50 used 24.85% more GPU time and 6 MiB more work memory. Its mean
was 0.619 ms below the experimental 4 ms target. This is a vsync-paced
synthetic measurement. It excludes scene production, readback and the
separate seed from the reported generation span.

## Quality against a rendered midpoint

After a confirmed blank following each flow's first timing window, the
renderer reset history and ran a separate color scene at two speeds.
A textured disc crosses a panning grid behind fixed foreground slats.
Text remains fixed. Endpoints use even ticks. The reference uses the
odd tick between endpoints. Each speed uses 16 pairs with one of 16
staggered 4×4 sampling offsets per pair, totaling 2,073,600 RGB sites
per flow per speed. No quality pass contributes to the displayed FPS.

| Disc speed per source interval | Flow | RGB MAE ↓ | PSNR dB ↑ | Motion area MAE ↓ | HUD area MAE ↓ | Large errors ↓ |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 12 px | 33 | 4.617 | 25.56 | 6.652 | 4.451 | 7.48% |
| 12 px | 50 | 2.528 | 28.57 | 4.291 | 4.078 | 3.49% |
| 36 px | 33 | 6.729 | 22.72 | 11.104 | 9.122 | 11.12% |
| 36 px | 50 | 4.205 | 24.97 | 8.115 | 8.373 | 6.43% |

Errors are measured in 8-bit code values. PSNR uses pooled squared RGB
error. A large error means at least one channel differs by 32 or more.
The motion area is 1088×440 at (256,320). The 672×56 HUD area at (64,64)
includes background. Flow 50 reduced sampled RGB MAE by 45.24% and 37.51%
respectively and had lower error on all 32 paired midpoints. At 36 px,
pair 8, the 96×64 crop at (932,496) shows residual edge blur in both
outputs. The frames share one deterministic path. They do not establish
perceptual superiority across games, HDR, sustained loads or other hardware.

## Reproduction

Use the [SDK prerequisites](../../sdk/README.md) and the Present Lab
packaging tools. Keep the image, console logs and captures local.

```sh
OF_NATIVE_LAB=73 OF_COMPARE75=1 bash games/present/package.sh "$PS5_VULKAN" "$OUT/lab75"
python3 -B games/present/native_graph/test_resize50.py
python3 -B games/present/test_analyze75.py
python3 -B games/present/analyze75.py "$RUN_LOG" --crops "$OUT/crops"
```

The comparison uses the Lab 73 presentation loop and Lab 75 markers.
Capture a complete live log including the exit event. The console ring
can wrap during crop transmission. The optional new output directory
receives lossless RGB PPM crops for the rendered reference and both flows.
They are read from tiled memory before display conversion.
