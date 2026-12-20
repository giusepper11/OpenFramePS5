# FG Compact SDK

This optional C99 archive takes 1920×1080 renderer inputs, resolves and interpolates at that size, then writes guarded 3840×2160 tiled BGRA8 output. It uses the pinned AMD optical flow and interpolation shaders and a Compact resolve. The full temporal upscaler is not instantiated. Scene rendering, VideoOut registration, input, pacing and flips belong to the application.

## Build without a viewer

Run from the repository root on Linux or WSL. Use the [reference modules](fsr31-reference.md) and [inventory instructions](ps5-radv.md#reproduce-the-object-check), Python 3, Bash, glslangValidator, spirv-val, a C99 compiler, ar and Vulkan headers. For PS5 use LLVM 18 and the prepared PS5_Vulkan checkout pinned in tests/ps5/link.sh.

```sh
node tests/ps5/inventory.mjs build/reference-a build/native-check/inventory.h
bash tools/build_compact.sh build/native-check/inventory.h build/compact-host
cc -std=c99 -DOF_ENABLE_RADV -Ibuild/compact-host/include tests/ps5/test_compact_sdk.c \
    build/compact-host/lib/libopenframe-compact.a -lm -o build/compact-host/smoke
build/compact-host/smoke
PS5_VULKAN=/path/to/PS5_Vulkan bash tools/build_compact.sh \
    build/native-check/inventory.h build/compact-ps5
```

Use separate prefixes for host and target. The installed SDK contains public headers and lib/libopenframe-compact.a. Supply Vulkan headers and link the target runtime and math library. The default CMake CPU package stays separate. Retain the project and FidelityFX notices with binaries.

## Renderer contract

Define OF_ENABLE_RADV before including openframe/fsr31.h and openframe/compact.h. Provide a live of_fsr_radv_device with instance, physical and logical devices, resolver, synchronization mode and queue family. Use queue zero with compute and transfer support and VK_EXT_external_memory_host. Serialize calls on this queue.

1. Create one context with of_compact_create. Import four consecutive 32 MiB VideoOut slots once through of_compact_import_display. Align the base to 2 MiB. The caller keeps the device and display allocation alive through of_compact_destroy.
2. Advance of_compact_jitter once per real image. Apply the offset in render pixels, positive right and down. Supply that offset, elapsed seconds between endpoints, tangent of half the vertical field of view and the far plane. The near plane is 0.05.
3. Finish rendering and make writes visible before dispatch. Keep single-sample images in GENERAL on the same queue family until the synchronous call returns. Use transfer sources for color, depth and motion and storage views for front, reactive_view and optional layers.

| Input | Format and meaning |
|---|---|
| color, front | RGBA32F linear final scene image and its view |
| depth | R32F device depth |
| motion | RG32F previous minus current in render pixels, excluding jitter |
| reactive_view | R32F reactivity for generated pairs |
| background, layer | When layers is enabled, RGBA16F rear color and coverage, RGBA32F rear motion XY, depth Z and front opacity W |

The auxiliary reactive and composition image handles can be zero. Set generate for interpolation and reset on a cut. A zero-initialized frame disables layers and the optional HUD. Reserve slot and (slot + 1) modulo four until display retirement.

```c
of_compact_result output;
const char *error = NULL;
if (!of_compact_dispatch(context, &frame, &output, &error))
    return 0;
if (output.generated)
    queue_flip(frame.slot);
queue_flip((frame.slot + (output.generated != NULL)) % 4);
```

Here queue_flip represents the application's paced presentation. First frames, resets and generation switches emit only a real image. Set hold only to duplicate a lone endpoint into the successor slot. Output pointers refer to tiled display memory. The caller releases borrowed resources. Invalid input clears the result without advancing history. Recreate the context after a recording or submission error.

of_compact_live and of_compact_peak track owned effects allocations against 256 MiB. The imported 128 MiB, renderer images, CPU memory and driver internals are separate. of_compact_us reports GPU intervals when queries are available. Use of_compact_profile_reset and of_compact_profile_dump for per-pass TSV data.

## Embedded profiles 20 and 21

Enable SP_EMBEDDED=1 in addition to the paired flags to use the [embedded recorder](fg-vulkan.md). The viewers alternate two depth attachments, submit scene and effect command buffers together and wait on a single fence before committing. The viewer owns output, HUD and display. The two stages of the GPU timer measure resolve plus interpolation and paired presentation. Rendering and CPU waits are outside these stages. The new budget trials plan required bytes without allocating backing. The measured total includes the actual extra depth attachment, midpoint and HUD, excluding existing render targets, imported VideoOut and driver costs.

Run the integration command below with SP_EMBEDDED=1. For PS5 builds retain the profile 19 packaging flags and add SP_EMBEDDED=1. Hangar uses profile 20. Sponza uses 21 to size its attachments to the processing extent. Save the numbered profile TSV, pace binary and corresponding compact budget log as profile.tsv, pace.bin and budget.tsv. Run `node tests/ps5/analyze_embedded.mjs Sponza DIRECTORY` or substitute Hangar. The analyzer checks tag sequencing and flip counts and excludes warmup frames.

### Repeatability check

Use at least three fresh launches per viewer for the v0.1.1 check. Keep
the console, firmware, SDR display mode, build, SDK archive, assets and
viewer settings fixed. Record their identifiers and the run order with
the logs. Save each complete tour in a separate directory as described
above. Keep failed attempts and record the reason for any missing files.
Run from the repository root with the Node.js version used for development.

```sh
node tests/ps5/analyze_embedded.mjs Hangar hangar/1 hangar/2 hangar/3 > hangar.json
node tests/ps5/analyze_embedded.mjs Sponza sponza/1 sponza/2 sponza/3 > sponza.json
```

Check the exit status before using a report. Multiple directories enable
comparison. Duplicate pace files, malformed captures and inconsistent
allocation sizes abort analysis. Verify build identity separately.
A timestamp fallback anywhere or a measured interval above 25 ms produces
a report and a failing exit status. Single-directory mode retains the
original diagnostic output.

Each section skips 30 warmup endpoints and measures 150 pairs in Hangar
or 210 in Sponza. The summary gives minimum, median and maximum across
runs per section, including the spread of individual run p95 intervals.
The over-25-ms count sums measured intervals across runs. Full per-run
records follow in command-line order. Check display FPS against 59.94 Hz,
compare GPU milliseconds per pair and tracked peak bytes with the
[baseline](../openspec/changes/migrate-viewers-embedded-fg/results.md),
and inspect outliers before drawing conclusions. Short series describe
variation and cannot establish a performance improvement. Sample-to-flip
times exclude controller and panel delay.

## Integration checks

Run `SP_COMPACT_PAIR=1 bash tests/ps5/check_compact.sh SPONZA_BIN HANGAR_BIN INVENTORY_DIR/inventory.h` with a Vulkan ICD supporting external host memory and ray queries. The test uses synthetic display slots. It checks rejected inputs, budget exhaustion, a midpoint across slots 3 and 0, and a reset. Only the console measures display throughput.
