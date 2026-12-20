# Hangar RT build 9 on PS5

Build 9 generates at 1920×1080 and presents both frames at 3840×2160. The new presentation filter borrows real endpoints from FG before rotation. The correction affects the generated image before the HUD. Profiles 16 and 17 used byte-identical generated presentation and temporal shader headers with separate capture names. The complete raw replay streams had matching SHA-256 digests. Both image readbacks matched their packages and the console was idle after each run.

## Timing and memory

Rates include generated frames. Each section excludes 30 warmup frames and measures 150 pairs from confirmed display intervals. GPU values are milliseconds per pair, excluding rendering and display waits. Captures are separate fixed-step replays.

| Mode | FPS 16 | FPS 17 | Build 8 effects | Build 9 effects 16 / 17 | Presentation 16 / 17 |
|---|---:|---:|---:|---:|---:|
| Raster | 59.940 | 59.940 | 4.308 | 5.039 / 5.039 | 1.845 / 1.846 |
| Shadows | 59.940 | 59.940 | 4.630 | 5.323 / 5.315 | 1.843 / 1.843 |
| Reflections | 59.940 | 59.940 | 4.343 | 5.058 / 5.058 | 1.843 / 1.843 |
| Both | 59.741 | 59.940 | 4.344 | 5.064 / 5.058 | 1.843 / 1.843 |

Both runs peaked at 204792144 tracked bytes (195.31 MiB), unchanged from build 8 with 60.69 MiB headroom. Four imported slots account for 128 MiB separately. Driver overhead, borrowed scene resources, game assets and CPU memory are outside the 256 MiB gate. The extra endpoint reads and reconstruction cost GPU time without additional persistent surfaces. The first combined section took about one extra refresh. Section averages do not establish even pacing.

## Image stability

Profiles 12, 15 and 16 correspond to builds 7, 8 and 9. Each motion region contains 34 frames of the combined lighting replay (about 0.57 seconds). Step/detail divides mean absolute frame change by mean spatial gradient. Excursions measure midpoint pixels outside the neighboring endpoints' mean RGB code range by more than eight levels at a fixed screen coordinate. True motion also affects these metrics.

| Region | Step/detail 7 / 8 / 9 | Excursions % 7 / 8 / 9 | Gradient change 8 → 9 |
|---|---:|---:|---:|
| wing | 0.539 / 0.564 / 0.542 | 0.526 / 0.721 / 0.143 | 0.08% |
| silhouette | 0.484 / 0.520 / 0.503 | 0.075 / 0.389 / 0.062 | 0.06% |
| reflection | 0.351 / 0.381 / 0.375 | 0.004 / 0.012 / 0.001 | -0.00% |
| shadow | 0.312 / 0.368 / 0.341 | 0.054 / 0.756 / 0.033 | -0.14% |

The four real UHD frames and 68 real crops matched build 8 exactly. All 64 midpoint crops with both neighbors available matched the correction formula within one quantization code. The first generated crop of each sequence lacks its preceding real crop. The combined UHD midpoint's RGB MAE against build 7 fell from 0.540 to 0.451. That generated reference is not ground truth.

The floor stripe showed smaller intensity jumps without an obvious new double contour around the aircraft. Normalized variation improved in all regions versus build 8, though shadow variation remained above build 7. Excursion suppression is directly targeted by the filter and cannot prove fidelity. In particular, a thin feature moving quickly across the same pixel can fall outside the endpoint range. The correction cap reduces that risk.

Linux software Vulkan on synthetic scanout passed reset, output and budget checks on both scenes. The host comparator verified unchanged endpoints and bounded midpoint corrections. Five presentation variants passed shader validation. The native SDK and consumer suites passed 25 and three tests respectively.
