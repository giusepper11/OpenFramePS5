# Labs 70–72 — AGC SDK integration

## Lab 70 · C99 API

See [the standalone build and integration guide](../../sdk/README.md) and
[example](../../sdk/example.c). The SDK archive contains the API, runtime,
native recorder, graph and GPU command encoder. The viewer supplies its
own memory allocator, producer fences, presentation shaders, display
registration, real-frame fallback and telemetry. It calls the SDK through
the public header. The MIT library has no dependency on this component.

## Lab 71 · Tiled input

Both clients import two 64 MiB allocations as optimal color targets on the
pinned PS5 driver. The AGC graph and the real-frame and summary programs
read the same addresses with uncompressed 64 KiB R_X RGBA16F descriptors.
Each 128×64 tile occupies 65536 bytes. At 3840×2160 the allocation must
cover 30×34 tiles. There is no staging image or image-to-buffer transfer.
The input images and the PQ10 output must be disjoint. No other tiling,
DCC, extra XOR, subresource offset, arrays or multisampling are supported.
The caller owns layout verification. Do not infer a compatible layout from
the Vulkan optimal flag or allocation size alone.

## Lab 72 · Independent clients and sustained runs

Use the [Lab 69](surface69.md) environment and the same private assets.
The prebuilt RADV release and the PS5 toolchain are needed for the clients.
The separate library build needs only the platform toolchain and local
graph inputs. Keep packages and captures local.

```bash
export OF_NATIVE_LAB=64 OF_COMPACT65=1 OF_RUNTIME67=1 OF_SCENE68=1 OF_ASYNC69=1
export OF_SDK72=1 OF_TILED71=1 OF_SOAK72=1800
bash games/present/package_viewer.sh hangar "$PS5_VULKAN" \
    "$HANGAR_BIN" "$HANGAR_CREDITS" "$OUT/rt72"
OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza "$PS5_VULKAN" \
    "$SPONZA_BIN" "$SPONZA_CREDITS" "$OUT/sp72"
cmp "$OUT/rt72/link/sdk/lib/libopenframe_agc.a" "$OUT/sp72/link/sdk/lib/libopenframe_agc.a"
```

Unset OF_TILED71 for linear FP16. Set OF_SOAK72=0 for one 120-pair
window. Both clients use the same lab slot. Back up the idle title, deploy
one image at a time, capture each run through process exit, then restore
and verify the original. Keep one complete launch per log. Compare each
capture with the same scene from Lab 69.

```sh
python3 games/present/analyze72.py "$RT72_LOG" "$RT69_LOG"
python3 games/present/analyze72.py "$SP72_LOG" "$SP69_LOG"
```

The startup probe presents a synthetic gray 1920×1080 SDR buffer, blanks,
then registers 3840×2160 PQ10 buffers. This tests buffer switching without
changing system display settings. The SDK bypasses the SDR profile. The
following scene is real 3D HDR. Each client first rejects a one-byte budget,
opens, shuts down, checks all three allocations returned and reopens.
Every window replays 120 pairs. The caller disables generation, verifies
bypass, enables generation, simulates an unready source, checks the
allocation count and sizes and restarts history between windows. This
keeps the camera and history comparable with Lab 69.

Reported FPS uses confirmed intervals inside the windows. Window resets,
the first flip of each window and the SDR probe are outside that rate.
The summary samples 192 positions per output and logs signatures at the
first and last pair. Matching signatures do not establish full-frame
identity. Allocation checks cover SDK and tracked application resources,
not driver internals or process-wide memory growth.

## Sustained PS5 results

One complete run per scene with tiled inputs. A separate interrupted run
and all diagnostic runs are excluded. The standalone build and both clients
produced byte-identical static libraries. Each capture had one seed per
window, no timestamp fallback and confirmed runtime and display release.

| Scene | Seconds | Windows | Pairs | Output fps | Mid mean / max ms | Intervals above 25.025 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Hangar RT | 1803.598 | 297 | 35640 | 39.794 | 7.612 / 16.189 | 35640 / 70983 |
| Sponza | 1801.256 | 448 | 53760 | 59.940 | 7.532 / 15.798 | 0 / 107072 |

All logged first and last signatures matched the corresponding linear Lab 69
run. Hangar still alternated long and short intervals. Sponza completed all
53760 producer fences by the real-flip check. Every window reported 170 MiB
of non-display allocations, including two 64 MiB shared render targets,
38 MiB of runtime storage and 4 MiB of presenter storage. With another 64 MiB
for display and the renderer's live allocations, tracked totals were
750.98 MiB for Hangar and 579.43 MiB for Sponza. No incremental savings over
Lab 69 were measured. The 42 MiB runtime plus presenter figure assumes the
caller already has both compatible images.

VideoOut reported resolution 2 and dynamic range 2 even during the synthetic
SDR flip. Buffer registration switched successfully. A physical HDMI mode
change was not established. Both applications completed and returned to idle.
The shell reported exit spawn warning 0x80aa001a after the matching process
exit, as in Lab 69.

## Hangar motion diagnostic

Set OF_COMPARE72=1 and OF_SOAK72=0 for a separate Hangar run. This adds
readback overhead and sample storage. Exclude its timings from performance
comparisons. It saves a 240×135 grid of ten-bit PQ green codes per output
before scanout. The client then renders twice without generating any frames.
The first pass replays the integer camera and animation ticks. The second
uses a half-step camera and averages adjacent baked transform matrices.
This approximates animated poses, especially where rotations change.
The diagnostic counts absolute code differences above 64 in the ceiling
and rear doorway regions. The threshold is a diagnostic choice, not a
perceptual quality criterion.

In the PS5 comparison, 0 of 3888000 integer-tick samples changed between
the real outputs with generation enabled and the real-only replay. At the
end of the camera path an animated object passes in front of the ceiling.
The real-only pass changed 445 of 1219 ceiling samples above threshold
between ticks 118 and 119. At half ticks 118.5 and 119.5 the interpolated
frame differed from the motion-adjusted reference at 348 and 291 ceiling
samples respectively, versus 14 and 12 of 1320 doorway samples. A preliminary
test that held object animation at the older tick overstated the final
ceiling discrepancy. These discrepancies occur before video compression.
The scene motion and the reset to the initial camera are visible independently
of interpolation. Rapid occlusion remains a midpoint quality limitation.
