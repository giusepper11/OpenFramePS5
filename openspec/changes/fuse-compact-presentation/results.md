# Hangar RT build 10 results

The PS5 viewer uses 1920×1080 input and interpolation, with guarded 3840×2160 output. Profile 17 is the build 9 baseline. Profile 18 writes the same two slots in one compute dispatch. It reuses the current real resolve before the HUD and keeps two distinct display flips. Reset frames use a single output.

| Mode | FPS | Presentation 9 → 10 | Effects 9 → 10 |
|---|---:|---:|---:|
| Raster | 59.940 | 1.846 → 1.352 | 5.039 → 4.547 |
| Shadows | 59.940 | 1.843 → 1.351 | 5.315 → 4.875 |
| Reflections | 59.940 | 1.843 → 1.350 | 5.058 → 4.579 |
| Both | 59.940 | 1.843 → 1.351 | 5.058 → 4.580 |

GPU times are milliseconds per pair. Presentation compares two separate intervals with one paired interval. Effects include generation and presentation, excluding scene rendering and flip waits. Each mode measured 150 pairs after 30 warmup frames. FPS includes generated images and reports section averages. A single timed run does not establish long-term frame pacing.

Both builds used 204792144 tracked bytes (195.31 MiB) at peak. The owned cap was 256 MiB. Imported VideoOut slots (128 MiB), borrowed renderer inputs, driver and CPU memory are separate.

The complete raw replay matched build 9 byte for byte. It includes eight HUD-free UHD images and four 34-frame regions in the combined lighting mode. These deterministic samples do not cover all possible movement. The package matched its readback, the prior image was preserved and the viewer exited after replay.

The Linux software Vulkan checks used simulated VideoOut. Both Sponza and Hangar matched the build 9 host outputs including slot wrap. The shader variants passed SPIR-V validation. All 25 native SDK tests and three consumer checks passed.
