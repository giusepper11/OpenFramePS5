# Lab 78 · Flow 33 profile matrix

The fixed AGC profiles use separate motion scratch images, 4 KiB internal
alignment and local acquires. Caller-owned surfaces retain their original
alignment. The pinned host packs were exercised with mocked GPU submission.
The following times come from a separate PS5 run.

| Tiled profile | SDK MiB | Real list ms | Added list ms | Mean ms | p95 ms | Max ms | Confirmed FPS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1080p SDR | 14 | 2.519 | 0.232 | 2.751 | 2.993 | 3.123 | 59.940 |
| 1080p HDR | 14 | 2.524 | 0.260 | 2.783 | 2.793 | 3.019 | 59.940 |
| 1440p SDR | 18 | 2.949 | 0.413 | 3.361 | 3.500 | 3.743 | 59.940 |
| 1440p HDR | 18 | 2.998 | 0.466 | 3.464 | 3.476 | 3.526 | 59.940 |
| 2160p SDR | 32 | 4.045 | 0.924 | 4.969 | 4.979 | 5.189 | 59.940 |
| 2160p HDR | 32 | 4.151 | 1.044 | 5.195 | 5.203 | 5.424 | 59.940 |

Each window alternates two synthetic neutral patterns for 60 pairs.
The SDK generates a midpoint from tiled RGBA8 or tiled linear FP16.
VideoOut registered each requested buffer size and format. All 720 flip
intervals used display timestamps and the longest was 16.703 ms. Two sampled
neutral levels per midpoint passed. The console reported the same physical
output status (resolution 2, dynamic range 2) throughout. This checks SDR
and PQ buffers on an HDR-enabled system. It does not establish HDMI mode
switching, SDR-only display compatibility or full color accuracy.

Generation excludes the seed, producer, CPU work and presentation. The
4K real list alone exceeded 4 ms on average. Memory excludes the separate
test allocations of 128 MiB for endpoints and 64 MiB for scanout. The
short windows do not measure sustained load or image quality in games.

Use the [SDK prerequisites](../../sdk/README.md) with the local lab tools.

```sh
OF_NATIVE_LAB=73 OF_PROFILE78=1 bash games/present/package.sh "$PS5_VULKAN" "$OUT/lab78"
python3 -B games/present/analyze76_78.py "$LOG"
```
