# Embedded viewer measurements

Both applications use the same PS5 libopenframe-fg.a, SHA-256 3fedea9c6035faf8bb846e55b09009e6c5f3f15f8f5f581036073a98e82c4209. The host submits the scene and the SDK plus presentation commands in order with one fence per real frame. Both process at 1920×1080 and present 3840×2160 SDR. The host still waits for that fence before the flip and history commit. No concurrent frame processing is assumed.

## Method

Profile 19 is the previous paired implementation. New GPU timestamps bracket resolve plus FG (including optional layer correction) and paired UHD presentation including the overlay. They exclude the scene draw, CPU time and display waits. One run per section cannot establish a statistically repeatable GPU improvement. Each section excludes 30 warmup endpoints. Display FPS includes generated frames. Measured intervals come from confirmed VideoOut timestamps. The time from the benchmark's simulation sample to a confirmed flip is a software proxy, without controller or panel latency. No input latency reduction is inferred from the old profile.

The tracked peak sums SDK requirements, host midpoint plus HUD (16715840 bytes) and one extra depth attachment (8896512 bytes at 1080p). Existing renderer inputs, the 128 MiB VideoOut allocation and driver costs are separate. The old path copied depth twice and motion once. Borrowing views removes 33177600 bytes of logical image copies per real frame, around 948 MiB/s at 29.97 real FPS. Physical bandwidth was not measured.

## Hangar RT 12, profile 20

Average GPU time per pair went from 4.642 to 4.523 ms. SDK peak 153669904 bytes, total 179282256 bytes (170.98 MiB), down from 204792144. Four sections measured 150 pairs each. All 1436 flip tags including warmup were confirmed. No timestamp fallback or measured interval over 25 ms. Eight UHD images and four 34-frame crops matched profile 19 byte for byte. Replay SHA-256 f021e72b4fff2c47032d8032406c80a144eff6b228e1f9e0a5ae5398bfdc2389.

| Mode | FPS | FG ms | Present ms | Total ms | Interval p95 ms | Maximum ms |
|---|---:|---:|---:|---:|---:|---:|
| Raster | 59.940 | 3.023 | 1.349 | 4.372 | 16.689 | 16.700 |
| Shadows | 59.940 | 3.323 | 1.350 | 4.673 | 16.689 | 16.724 |
| Reflections | 59.940 | 3.169 | 1.349 | 4.518 | 16.690 | 16.700 |
| Combined | 59.940 | 3.177 | 1.350 | 4.527 | 16.688 | 16.716 |

Median sample-to-flip ranges were 23.258–23.259 ms for midpoints and 39.942–39.943 ms for real frames.

## Sponza

Profile 20 retained 3840×2160 attachments with a 1920×1080 viewport. All six endpoint comparisons matched the previous report but all six midpoint comparisons differed. The additional depth attachment required 33587200 bytes. Profile 21 creates actual 1920×1080 attachments for the borrowed views while keeping UHD scanout.

### Sponza 21

Average GPU time per pair went from 5.125 to 4.976 ms. SDK peak 171364624 bytes, total 196976976 bytes (187.85 MiB), down from 231334224. Six cameras measured 210 pairs each. All 2874 tags including warmup were confirmed without timestamp fallback. No measured interval exceeded 25 ms. Median sample-to-flip ranges were 23.253–23.254 ms for midpoints and 39.937–39.938 ms for real frames.

| Camera | FPS | FG ms | Present ms | Total ms | Interval p95 ms | Maximum ms |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 59.940 | 3.394 | 1.427 | 4.821 | 16.688 | 16.701 |
| 2 | 59.940 | 3.391 | 1.648 | 5.039 | 16.689 | 16.698 |
| 3 | 59.940 | 3.400 | 1.582 | 4.982 | 16.688 | 16.698 |
| 4 | 59.940 | 3.393 | 1.654 | 5.047 | 16.687 | 16.695 |
| 5 | 59.940 | 3.407 | 1.509 | 4.916 | 16.687 | 16.697 |
| 6 | 59.940 | 3.402 | 1.649 | 5.051 | 16.686 | 16.698 |

The six real-frame reports matched profile 19. Midpoint reports still differ slightly. Mean absolute RGB error against the same full FSR references was 3.216818 in profile 19, 3.218099 in 20 and 3.216790 in 21 on the 0–255 scale. The largest absolute change in per-camera midpoint MAE from 19 to 21 was 0.000226 or less. Aggregate metrics cannot establish pixel identity.

## Validation

Both packages matched console readbacks. Budget logs recorded completion and teardown and the manager reported no running title after both runs. Kernel logging was disconnected. The installed images are Hangar RT 12 and Sponza 21. The Linux synthetic VideoOut pairs matched both prior host exports byte for byte. The independent software Vulkan recorder passed copied and borrowed 720p and 1080p tests. The PS5 SDK package passed its separate consumer cross-link. Legacy timer, budget and Compact consumer checks passed, as did the portable 25 tests and three distribution checks.
