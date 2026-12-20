# Hangar RT build 8 on PS5

The diagnostic used 1920×1080 real endpoints and interpolation, followed by adaptive presentation to 3840×2160. The temporal filter, generated frame history policy and HUD were unchanged. Profile 10 is the earlier full FSR path. Profile 12 is build 7. Profiles 13, 14 and 15 were tested on the console. Profile 15 is installed.

## Hardware

Each section measures 150 pairs after 30 warmup frames. GPU times are milliseconds per pair excluding rendering and flip waits. Rates include generated frames and describe section averages.

| Mode | FPS | Presentation | All effects 12 | All effects 15 |
|---|---:|---:|---:|---:|
| Raster | 59.940 | 1.115 | 3.987 | 4.308 |
| Shadows | 59.940 | 1.113 | 4.329 | 4.630 |
| Reflections | 59.940 | 1.114 | 4.007 | 4.343 |
| Both | 59.940 | 1.113 | 4.006 | 4.344 |

Tracked peak through replay was 204792144 bytes with 128 MiB external VideoOut. Borrowed inputs, driver allocations and game assets are outside the 256 MiB gate. Readback matched the package, rollback images were retained and the app exited.

## Motion comparison

Four 512×320 regions were captured in a separate deterministic replay with both RT effects. Each includes 34 frames spanning about 0.57 seconds. Detail is mean absolute spatial gradient on mean RGB code. Gap is the absolute difference between real and midpoint mean gradients. Step/detail divides frame change by spatial detail. Excursions count midpoint pixels more than eight levels outside both neighboring real endpoints at fixed screen coordinates. All are proxies affected by motion and occlusion.

| Region | Gain vs 12 | Gap 12 / 13 / 14 / 15 | Step/detail 12 → 15 | Excursions % 12 → 15 |
|---|---:|---|---|---|
| wing | 2.45% | 0.321 / 0.508 / 0.427 / 0.323 | 0.539 → 0.564 | 0.526 → 0.721 |
| silhouette | 2.04% | 0.219 / 0.329 / 0.285 / 0.222 | 0.484 → 0.520 | 0.075 → 0.389 |
| reflection | 2.92% | 0.117 / 0.194 / 0.166 / 0.116 | 0.351 → 0.381 | 0.004 → 0.012 |
| shadow | 3.15% | 0.002 / 0.205 / 0.127 / 0.007 | 0.312 → 0.368 | 0.054 → 0.756 |

## UHD pairs

Mean absolute RGB error relative to the matched full path. Its generated images are references only. Each final motion crop matched its UHD source.

| Mode | Kind | Build 7 | Build 8 |
|---|---|---:|---:|
| 0 | real | 1.625 | 1.515 |
| 0 | mid | 1.414 | 1.232 |
| 1 | real | 1.603 | 1.495 |
| 1 | mid | 1.398 | 1.222 |
| 2 | real | 1.912 | 1.806 |
| 2 | mid | 1.673 | 1.496 |
| 3 | real | 1.914 | 1.808 |
| 3 | mid | 1.676 | 1.500 |

## Interpretation

Profile 15 was selected because it most closely preserved the real/mid gradient balance in every region while improving the mean gradient over build 7. It restores a little contrast to wing markings and reflective lettering, though the text remains soft. The full-path comparison improved across all eight UHD images. These changes do not establish identical temporal stability. Normalized frame change increased in all four regions, most on the shadow and floor stripe. There the endpoint excursion fraction rose from 0.054% to 0.756%. The strong midpoint correction can accentuate local variations even when average contrast matches. The capture is short and does not measure long-term shimmer or flip pacing.

The host runs used software Vulkan and synthetic VideoOut for Sponza and Hangar. Both passed budget refusal, pair production and identical reset replay. Shader validation covered the baseline, Compact, stable and detail configurations. The native suite passed 25 SDK tests and three consumer checks.
