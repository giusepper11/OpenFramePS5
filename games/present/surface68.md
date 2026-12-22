# Lab 68 — live Hangar RT and Sponza in 4K HDR

The viewer uses RADV for 3D rendering and the independent [Lab 66 archive](surface66-67.md)
for LSFG 4.0 Flow 33 X2. Both console builds produced the same archive as Lab 67.
Keep the images, scene files and generated shaders private.

## Reproduce

Use the [Lab 65 prerequisites](surface65.md) and the matching OPS1 v2 assets
and credits from both viewers. Use a fresh output directory for each image.
Both packages target the same PPSA99321 Hangar lab slot. Back up its original
image and verify restoration after testing.

```bash
export OF_NATIVE_LAB=64 OF_COMPACT65=1 OF_RUNTIME67=1 OF_SCENE68=1
bash games/present/package_viewer.sh hangar "$PS5_VULKAN" \
    "$HANGAR_BIN" "$HANGAR_CREDITS" "$OUT/hangar68"
OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza "$PS5_VULKAN" \
    "$SPONZA_BIN" "$SPONZA_CREDITS" "$OUT/sponza68"
```

Run games/present/check.sh for synthetic host checks. On PS5 capture one
complete PresentLab log per launch, including the runtime and display release
lines. Match the process exit to the launched process.

## Pipeline

Each camera advances by 1/30 s per source frame, independent of wall time.
Hangar profile 3 enables ray-query shadows and reflections. Sponza draws the
animated objects. The render pass uses a 3840×2160 FP16 color target and
D32 depth. Seven auxiliary targets and the CPU readback buffer are omitted.
The fragment shaders convert linear lighting from Rec.709 to BT.2020 before
SDR tone mapping, with 203 cd/m² reference white and a 1000 cd/m² channel cap.

One GPU image-to-buffer copy per source writes linear RGBA16F into an imported
endpoint. Queue completion precedes AGC reads. The handoff uses the same
allocation and the runtime writes directly to a retired tiled PQ10 display slot.
The original render target still requires the transfer. Submission and display
are serialized. The first frame primes the producer outside the timed loop.

## PS5 measurements

Two launches per scene, each with 120 pairs, 239 confirmed flip intervals,
one seed, 120 distinct sampled midpoints and zero fallbacks. Times are wall
milliseconds including synchronization. Source includes transfer. Real and
midpoint include the summary pass. The midpoint includes first-pair seeding.
FPS is 239 divided by elapsed seconds between first and last confirmed flip.

| Scene / run | Source | Real | Mid mean | Mid p95 | Pair work | Output fps | Intervals >25.025 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Hangar RT 1 | 33.456 | 0.594 | 7.614 | 7.807 | 41.666 | 29.85 | 120 |
| Hangar RT 2 | 33.498 | 0.573 | 7.629 | 7.839 | 41.702 | 29.85 | 120 |
| Sponza 1 | 3.752 | 0.523 | 7.443 | 7.428 | 11.719 | 59.69 | 1 |
| Sponza 2 | 3.754 | 0.544 | 7.452 | 7.429 | 11.752 | 59.69 | 1 |

All six VideoOut checks per launch reported resolution 2 and dynamic range 2.
Peak sampled 10-bit PQ channel codes for real / midpoint were 751 / 746 in
Hangar and 589 / 589 in Sponza. The 16×12 sample grid checks packed real
color against the input, alpha and midpoint differences. It cannot establish
full-frame image quality, actual panel luminance or absence of artifacts.
The shell logged Exit spawn failed (0x80aa001a) after each matching NOTE_EXIT.
All runs confirmed release and returned to idle.

## Tracked memory

| MiB | Hangar RT | Sponza |
| --- | ---: | ---: |
| AGC runtime including commands | 38 | 38 |
| Shared source pair | 128 | 128 |
| Presenter commands and code | 4 | 4 |
| Two VideoOut slots | 64 | 64 |
| Live 3D renderer allocations | 581.01 | 409.47 |
| Combined tracked live allocations | 815.01 | 643.47 |

The log field tracked_peak covers the original Lab 67 scope of 234 MiB.
Add viewer_live once for the combined live figure. The Vulkan imports alias
the source pair. The renderer's measured peak equaled its live allocation
sum in each run. These figures exclude driver internals, executable mappings,
CPU scene data and other process memory. Only the 170 MiB non-display
integration fits the earlier 192 MiB budget when scene resources are excluded.
Hangar exceeds a 33.33 ms pair budget even before display waits. Sponza fits
that budget but still missed one refresh per launch.
