# FG Compact SDK validation

## Reuse

The standalone PS5 build and both viewer archives matched byte for byte (SHA-256 73b3b781a0c08d93a20f038399eafa3175d3db9619067a7a4e397971212db28c). Sponza 19 and Hangar RT 11 use profile 19. Prior images were backed up, each replacement matched its readback and the console reported no running title after each test.

## PS5 measurements

All ten sections averaged 59.940 displayed FPS including generated images, about 29.97 real FPS. Input and interpolation used 1920×1080 with 3840×2160 output. After 30 warmup frames, each camera measured 210 pairs and each lighting mode measured 150. GPU times sum effect passes per pair, excluding rendering and flip waits. Section averages cannot establish individual flip cadence or input latency.

| Section | Display FPS | Previous GPU ms | SDK GPU ms | SDK peak MiB |
|---|---:|---:|---:|---:|
| Sponza 1 | 59.940 | 4.421 | 5.216 | 220.62 |
| Sponza 2 | 59.940 | 4.293 | 5.007 | 220.62 |
| Sponza 3 | 59.940 | 4.405 | 5.244 | 220.62 |
| Sponza 4 | 59.940 | 4.292 | 5.035 | 220.62 |
| Sponza 5 | 59.940 | 4.434 | 5.229 | 220.62 |
| Sponza 6 | 59.940 | 4.299 | 5.018 | 220.62 |
| Hangar raster | 59.940 | 4.547 | 4.548 | 195.31 |
| Hangar shadows | 59.940 | 4.875 | 4.856 | 195.31 |
| Hangar reflections | 59.940 | 4.579 | 4.580 | 195.31 |
| Hangar both | 59.940 | 4.580 | 4.584 | 195.31 |

Tracked peaks were 231334224 and 204792144 bytes respectively. The 256 MiB cap excludes the 128 MiB imported display, borrowed renderer images, driver and CPU memory. Both budget traces passed validation.

Hangar profile 18 used the same pair algorithm. Mean effects time changed from 4.645 to 4.642 ms, with identical peak memory. All eight UHD images and four 34-frame crops matched the earlier replay byte for byte (SHA-256 f021e72b4fff2c47032d8032406c80a144eff6b228e1f9e0a5ae5398bfdc2389).

Sponza build 18 used profile 09 with unjittered inputs and spatial scaling. Its 212.18 MiB and 4.357 ms rose to 220.62 MiB and 5.125 ms with the guarded pair path. Across six real and six generated comparisons to the stored full FSR reference, mean absolute RGB differences on the 0–255 scale rose from 2.09 to 2.19 for endpoints and 1.94 to 3.22 for midpoints. This comparison changes filtering and jitter as well as packaging. It cannot isolate API overhead or determine temporal stability.

## Host checks

The independent C99 consumer linked and ran against the installed Linux archive. Software Vulkan with synthetic display memory reproduced both pre-extraction pair exports exactly. Checks included rejected inputs, budget denial and teardown, wraparound and reset. Shader validation and synthetic profile tests passed. The portable suite passed 25 tests and 3 installed consumer checks.
