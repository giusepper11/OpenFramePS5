# Lab 76 · 1080p SDR scene comparison

Hangar RT and Sponza ran on PS5 using the same SDK archive interface.
RADV renders tiled RGBA8 sRGB endpoints. A fixed white HUD is drawn before
interpolation. A separate presenter compute pass swaps red and blue for
BGRA8 scanout. The SDK remains independent of the client and renderer.

| Scene | Flow | Mean ms | p95 ms | Max ms | Confirmed FPS | Max interval ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Hangar RT | 33 | 2.711 | 2.724 | 2.735 | 59.940 | 16.704 |
| Hangar RT | 50 | 3.422 | 3.432 | 3.467 | 59.940 | 16.699 |
| Sponza | 33 | 2.708 | 2.724 | 2.739 | 59.940 | 16.701 |
| Sponza | 50 | 3.385 | 3.394 | 3.435 | 59.940 | 16.698 |

Each row uses one window of 120 consecutive pairs and 240 confirmed
intervals, Flow 33 first. No clock substitutions or intervals over 25 ms
occurred in these complete windows. The source cadence was 29.97 FPS.
Generation covers both AGC lists. It excludes the seed, scene rendering,
HUD, presentation conversion and vsync. The original CPU scanout copy
limited Hangar to 6.66 FPS. An initial GPU run had a log gap and a 33.364 ms
first interval. The table uses the complete repeat. These short runs do
not establish sustained performance or guarantee cold-start pacing.

## Sampled image error

After a confirmed blank and history reset, each flow ran 32 pairs at
twice the standard camera speed. The reference replay advanced the camera
and scene animation to odd ticks between even endpoints. Each pair uses
a staggered 8-pixel grid, totaling 1,036,800 RGB sites per row.

| Scene | Flow | RGB MAE | PSNR dB | Large error | HUD area MAE |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hangar RT | 33 | 3.480 | 27.30 | 3.35% | 3.130 |
| Hangar RT | 50 | 2.750 | 28.71 | 2.45% | 3.075 |
| Sponza | 33 | 5.039 | 27.25 | 3.38% | 6.429 |
| Sponza | 50 | 3.908 | 28.41 | 2.27% | 6.091 |

MAE uses 8-bit color codes. A large error means any channel differs by
at least 32. The HUD region includes the background. Flow 50 reduced MAE
by 21.0% and 22.4% respectively. Aggregate errors cannot isolate ghosting,
reflections or occlusion artifacts. The SDK uses 6 MiB more work memory
at Flow 50. The presenter and renderer are outside that budget.

## Reproduction

Use the [SDK prerequisites](../../sdk/README.md), pinned PS5 Vulkan tools
and local OPS1 v2 assets with their credits. Each package targets PPSA99320.
Keep the images and logs private.

```sh
OF_NATIVE_LAB=76 bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$HANGAR" "$HG_CREDITS" "$OUT/hangar"
OF_NATIVE_LAB=76 bash games/present/package_viewer.sh sponza "$PS5_VULKAN" "$SPONZA" "$SP_CREDITS" "$OUT/sponza"
python3 -B games/present/analyze76_78.py "$HANGAR_LOG" "$SPONZA_LOG"
```
