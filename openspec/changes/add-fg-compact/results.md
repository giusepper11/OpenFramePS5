# FG Compact on PS5

## Conditions

Sponza build 18 and Hangar RT build 6 used profile 09. The baseline was the earlier profile 06 on the same console with temporal FSR 3.1.6 and UHD generation. Both produce 3840×2160 VideoOut. Compact uses unjittered 1920×1080 input, flow and interpolation, then spatial scaling at presentation. The comparison changes several variables together.

Each section excludes 30 warmup frames. The Sponza run measured 210 pairs per camera and Hangar measured 150 per lighting mode. Display FPS uses confirmed midpoint intervals and includes 29.97 real frames per second. These are section averages. They do not prove uniform pacing or measure control latency.

## Memory and timing

| Viewer | Full live / peak MiB | Compact live / peak MiB | Headroom MiB | Flow ms full → compact | All effects ms full → compact |
|---|---:|---:|---:|---:|---:|
| Sponza | 1024.17 / 1119.33 | 212.18 / 212.18 | 43.82 | 4.008 → 1.110 | 13.513 → 4.357 |
| Hangar RT | 998.86 / 998.86 | 186.87 / 186.87 | 69.13 | 4.075 → 1.193 | 12.952 → 3.816 |

The previous Sponza startup probe included linear readback. Compare live bytes to avoid attributing that transient allocation to FG. The prior live figures include the upscaler. The 256 MiB cap covers tracked owned Vulkan effects allocations through replay. Four external VideoOut slots add 128 MiB per active viewer. Borrowed scene inputs, renderer assets, driver internals and CPU memory are outside the counter. These measurements establish no retail game memory allowance.

Both viewers rejected 32, 64 and 128 MiB construction trials, succeeded at 256 MiB, and released trial allocations and handles. Both completed replay and exited. Installed image readbacks matched the packaged SHA-256 digests. Rollback images were retained. Two early Sponza launches stopped before measurement because the viewer package used the old luma descriptor formats. The corrected packaging step verifies the compact inventory hash before compilation. No failed run contributes to these results.

GPU times are milliseconds per pair from timestamped commands including dependencies. All effects includes input handling, FG, optional layers and presentation, excluding scene rendering and display waits. Presentation increased from 0.549 to 0.966 ms in Sponza and from 0.549 to 0.720 ms in Hangar.

| Section | FPS full | FPS compact | Compact flow ms | Compact effects ms | RGB MAE real | RGB MAE mid |
|---|---:|---:|---:|---:|---:|---:|
| Sponza 1 | 59.940 | 59.940 | 1.109 | 4.421 | 1.956 | 1.935 |
| Sponza 2 | 59.940 | 59.940 | 1.109 | 4.293 | 1.914 | 1.874 |
| Sponza 3 | 59.940 | 59.940 | 1.111 | 4.405 | 1.856 | 1.664 |
| Sponza 4 | 59.940 | 59.940 | 1.109 | 4.292 | 1.859 | 1.576 |
| Sponza 5 | 59.940 | 59.940 | 1.110 | 4.434 | 2.698 | 2.537 |
| Sponza 6 | 59.940 | 59.940 | 1.110 | 4.299 | 2.251 | 2.039 |
| Hangar 1 | 59.940 | 59.940 | 1.110 | 3.723 | 1.562 | 1.413 |
| Hangar 2 | 59.940 | 59.940 | 1.430 | 4.086 | 1.543 | 1.401 |
| Hangar 3 | 59.741 | 59.940 | 1.115 | 3.728 | 2.079 | 1.823 |
| Hangar 4 | 59.940 | 59.940 | 1.116 | 3.729 | 2.105 | 1.849 |

## Image differences

The console compared one real and one generated UHD image per section against archived full-path FP32 captures after timing, with HUD disabled. RGB MAE is in 8-bit channel units. In Sponza, 5.08% of pixels in real images and 4.34% in generated images differed by more than eight levels in any RGB channel. Hangar measured 6.26% and 5.64% respectively. These differences include the change in reconstruction. A generated reference cannot establish true midpoint accuracy. The replays do not measure temporal shimmer or establish visual parity.

A separate Linux Lavapipe control comparing compact R16_UINT and R32_UINT luma histories produced byte-identical output for two real frames and a midpoint per scene with synthetic VideoOut. The 10.55 MiB saving in that control is a host result. The flow speedup on hardware includes the reduction in processing resolution.

See [profiling instructions](../../../tests/ps5/PROFILING.md) for reproduction.
