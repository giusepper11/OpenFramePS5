# Hangar RT build 7 validation

## Hardware

Profile 12 used four jitter phases at 1920×1080, depth-tested history from the last real endpoint, reactive accumulation and midpoint-only detail enhancement during 3840×2160 scanout. Temporal FSR remained off. Profile 11 is the earlier Compact path and profile 10 is FSR 3.1.6 with FG. Profiles 10 and 11 are previous matched PS5 runs.

| Mode | Build 7 FPS | Resolve ms | Effects ms before → after |
|---|---:|---:|---:|
| Raster | 59.94 | 0.33 | 3.721 → 3.987 |
| Shadows | 59.94 | 0.33 | 4.058 → 4.329 |
| Reflections | 59.94 | 0.34 | 3.741 → 4.007 |
| Both | 59.94 | 0.34 | 3.742 → 4.006 |

Each timing covers 150 pairs following 30 warmup frames. Displayed rates include generated frames. GPU times are per pair, excluding scene rendering and flip waits. Averages cannot establish uniform pacing. The tracked peak through replay was 204792144 bytes (195.31 MiB), up 8.44 MiB from profile 11, leaving 60.69 MiB. The 128 MiB imported VideoOut allocation, game inputs, driver and CPU allocations are separate. Budget trials, complete GPU sections and teardown passed validation. Installed image readback matched the package. The viewer exited and the console reported no foreground title.

## Captures

Eight HUD-free UHD frames and four 34-frame 512×320 crop sequences were captured after timing. All final crops matched the corresponding full images byte for byte. The fixed-step sequences cover about 0.57 seconds with both lighting effects enabled.

| Region | Mean absolute frame step 11 → 12 | Real/mid gradient gap 11 → 12 |
|---|---:|---:|
| Wing | 4.123 → 2.835 | 1.283 → 0.321 |
| Silhouette | 2.560 → 1.924 | 0.792 → 0.219 |
| Floor reflection | 1.329 → 0.796 | 0.550 → 0.117 |
| Shadow and floor stripe | 1.558 → 1.502 | 0.527 → 0.002 |

These are screen-space diagnostics on the mean of the 8-bit RGB channels. The gap compares mean absolute horizontal plus vertical gradients on real and generated frames. Motion, blur and aliasing all affect the numbers. The wing and shadow edges show less stair-stepping and smaller alternating sharpness changes. The floor reflection is steadier but reflected text and thin features are softer. The real wing gradient fell from 7.80 to 5.42 against 7.35 for the full path. No long trail was apparent around the sampled silhouette. This brief replay cannot exclude ghosting elsewhere.

With both lighting effects, RGB MAE relative to profile 10 fell from 2.124 to 1.914 on the real image and 1.874 to 1.676 on the midpoint. Real raster and shadow-only MAE rose from 1.577 to 1.625 and 1.561 to 1.603. The full path is a reference, not a true midpoint. No single change was isolated.

## Host verification

Linux software Vulkan with imported host memory passed both scenes, including allocation rejection, missing reactive input, valid pair generation and pixel-identical reset replay. The native suite passed 25 SDK and three consumer tests. Hardware figures above come only from the PS5 traces.
