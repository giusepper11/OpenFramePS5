# PS5 repeatability check for v0.1.1

On 2026-12-20 the [repeat protocol](compact.md#repeatability-check) used
the same physical PS5 running firmware 13.60 throughout. The console
reported PS5 (Prospero). Both installed images matched the saved
[v0.1.0 readbacks](../openspec/changes/migrate-viewers-embedded-fg/results.md)
by SHA-256 before testing.

| Viewer | Profile | Image SHA-256 |
| --- | ---: | --- |
| Hangar RT 12 | 20 | `528064dcc6d2805a855a9856cea43159a8668999c217be8345d2b61f3f87a4d3` |
| Sponza | 21 | `18182a07c55980498928c21bfc16e5c41c1870a303b49a02ca26731ec101f9f4` |

The patch changes host analysis. The installed viewers still process
1920×1080 inputs and present 3840×2160 SDR. Each launch starts from the
menu and uses the built-in tour. The order alternates Hangar and Sponza.
Kernel logging and external telemetry were active. The earlier baseline
had kernel logging disconnected. This series tests repeatability within
each viewer. It cannot establish a performance change between releases.

Each mode or camera discards 30 warmup endpoints. GPU timestamps cover
resolve, generation and paired presentation, excluding scene rendering,
CPU waits and post-tour replay. Each tour mean weights sections equally.
VideoOut timestamps measure display intervals including generated frames.
Sample-to-flip timing excludes controller and panel response.

## Timing and memory

| Viewer | Pairs per tour | Tour mean GPU ms per pair, in order | Display FPS | Tracked peak |
| --- | ---: | --- | ---: | ---: |
| Hangar | 600 | 4.517, 4.464, 4.522 | 59.940 | 170.98 MiB |
| Sponza | 1,260 | 4.974, 4.943, 4.945 | 59.940 | 187.85 MiB |

All 4,308 Hangar and 8,622 Sponza flip tags including warmup were
confirmed without timestamp fallback. None of the 11,160 measured
intervals exceeded 25 ms. The longest intervals were 16.765 ms in
Hangar and 16.756 ms in Sponza. Every launch had a matching process
exit, completed budget record, teardown and return to the menu.

The first three columns of timings summarize three section means each.
The last column gives the largest of three per-run p95 values.

| Section | Min GPU ms | Median GPU ms | Max GPU ms | Highest interval p95 ms |
| --- | ---: | ---: | ---: | ---: |
| Raster | 4.3728 | 4.3732 | 4.3738 | 16.688 |
| Shadows | 4.6839 | 4.6907 | 4.7072 | 16.689 |
| Reflections | 4.3883 | 4.4976 | 4.5208 | 16.689 |
| Combined | 4.3885 | 4.5043 | 4.5143 | 16.689 |
| Camera 1 | 4.8267 | 5.0474 | 5.0502 | 16.689 |
| Camera 2 | 4.8223 | 4.8231 | 5.0253 | 16.689 |
| Camera 3 | 4.9888 | 5.0115 | 5.0310 | 16.689 |
| Camera 4 | 4.8208 | 4.8212 | 5.0468 | 16.689 |
| Camera 5 | 4.9227 | 5.0579 | 5.0637 | 16.691 |
| Camera 6 | 4.8890 | 4.8906 | 5.0365 | 16.689 |

Section median sample-to-flip times ranged from 23.258 to 23.259 ms
for generated frames and 39.942 to 39.943 ms for real frames in Hangar.
Sponza ranges were 23.253–23.254 ms and 39.937–39.938 ms respectively.

Tracked peaks cover SDK allocations and additional viewer resources.
Existing renderer inputs, VideoOut buffers and driver costs are separate.
The in-process largest direct memory range during playback stayed at
11,249.625 MiB across 72 Hangar samples and 11,420.0625 MiB across
144 Sponza samples. These observations apply only to the tested viewers.

The independent exporter recorded 578 samples with a maximum spacing
of 1.016 seconds. All 454 samples attributed to a viewer reported a
12,288 MiB pool with no largest free range. Of 124 menu samples, 120
had a failed direct memory collector and four lacked the range. No
external free-range minimum or retail game allocation budget follows.

## Replay checks

All three Hangar visual streams matched the baseline byte for byte.
Sponza real-frame error reports matched across all six cameras. Generated
frame reports varied. Mean absolute RGB error against the full FSR
reference was 3.216793, 3.216847 and 3.216788 versus 3.216790 previously
on a 0–255 scale. Divide each midpoint RGB sum by 3 × 3840 × 2160,
then average the six camera scores. The largest absolute per-camera
change from the previous score was 0.000418 or less. These aggregate
scores cannot establish pixel identity or perceptual equivalence.

The tours suppress manual input. Controller behavior remains unverified.
