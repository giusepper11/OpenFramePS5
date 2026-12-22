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
