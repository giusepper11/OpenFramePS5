# Integrate Lossless Scaling frame generation

OpenFrame's Present Lab runs Lossless Scaling Frame Generation (LSFG) 4.0
from finished SDR color frames supplied by a cooperating renderer. Start
with Flow 33 at X2, using a nominal 30 Hz source and 60 Hz display. Game
simulation and input sampling continue at the source rate. LSFG uses only
the two color endpoints. The public pacing, interpolation and generation
headers can be used independently of the private LSFG graph.

## Build a native pack

On x86-64 WSL with Windows interop, use Python 3.12 or newer, Bash, the
original FGNG v2 kit archive from the [FGNG release](https://github.com/Swordpdf/ps5-fgng/releases/tag/v1.0.0),
and the pinned `Lossless.dll` (file version 3.3.0.0) from your local Steam
installation. See the [reference hashes](../games/present/lsfg4.md#private-reproduction).
Use Linux-style paths in WSL, including for Windows drives.

```sh
python3 games/present/build_lsfg4.py \
    --kit /path/to/fgng-lsfg4-kit-2.tar.xz \
    --dll '/mnt/d/SteamLibrary/steamapps/common/Lossless Scaling/Lossless.dll' \
    --output build/lsfg4-native-33
```

On x86-64 Linux or WSL, use `--prepared /path/to/kit/work` in place of
`--dll` if the kit has already saved its `res/` and `asm/` inputs. The CLI
defaults to Flow 33. Use `--flow 25` or `--flow 50` and a different output
directory to build another profile.

The builder extracts the verified archive into temporary local storage and
compares the result with the reference pack digest. On success, the new
directory contains `lsfg4.ngp` and `build.json`. The report records the
profile, input mode, pack size and hashes. Existing output directories are
preserved. Keep the pack, DLL and shader files local.

Use `python3 -B games/present/test_build_lsfg4.py` to check the CLI with
synthetic inputs. See the [native host recorder](../games/present/native_graph/README.md)
for checking a real pack in OpenFrame. For the Vulkan integration, prepare
the kit below.

For a native UHD PQ input and output test with the same three private
packs, see [Vulkan HDR Lab 63](../games/present/surface63.md).

### Experimental FP16 packs for Hangar RT

After preparing the kit below, build all three profiles in a fresh directory.
Use the same environment for the host checks and Hangar packaging.

```sh
export OF_HDR_PACKS="$PWD/build/hangar-fp16"
for flow in 50 33 25; do
    python3 -B games/present/build_lsfg4.py --experimental-hdr --flow "$flow" \
        --kit /path/to/fgng-lsfg4-kit-2.tar.xz --prepared "$OF_NGP_KIT/work" \
        --output "$OF_HDR_PACKS/$flow" || exit 1
done
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench14
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench15
```

Use a Hangar scene.bin for both checks. Follow [Lab 14](../games/present/surface14.md)
and [Lab 15](../games/present/surface15.md) for separate console runs. Unset
`OF_HDR_PACKS` to return to SDR. Keep each private `lsfg4-fp16.ngp`, report
and both replacement SPIR-V modules together. The pack requires FP16 external
surfaces. The standalone native SDR viewer accepts RGBA8 only.

The experiment sets H at byte 12 to one and uses RGBA16F for both endpoints,
scratch and generated color. Hangar supplies SDR. The input shader expands
normalized RGB to synthetic linear values via `7.5 * RGB^2.2`. The output
shader averages four samples in linear light and reverses the expansion for
1080p SDR VideoOut. Scores include both conversions. HDR10 output, display
luminance and equivalence to Windows HDR require independent validation.

#### Hangar RT on PS5 with synthetic FP16 input

Both console runs completed with confirmed handoff and process exit.
The [Lab 14](../games/present/surface14.md) rows below use normal load
and the 7.5 ms offset. Memory covers the graph only. The last two columns
come from the separate [Lab 15](../games/present/surface15.md) comparison
against rendered SDR midpoints. Lower RGB MAE is better.

| Flow | MID p95 (ms) | Graph (MiB) | Output FPS | Late intervals | MAE step 2 | MAE step 8 |
|---|---:|---:|---:|---:|---:|---:|
| 50 | 9.279 | 313.72 | 56.860 | 26/480 | 2.9693 | 3.6459 |
| 33 | 7.140 | 276.73 | 59.815 | 1/480 | 3.2876 | 3.8787 |
| 25 | 7.150 | 271.25 | 59.815 | 1/480 | 3.6029 | 4.1593 |
| 50 replay | 9.257 | 313.72 | 57.774 | 18/480 | — | — |

Flow 33 matched the cadence of 25 with lower error at both speeds.
Flow 50 had the lowest error but missed more intervals on both passes.
At the 10.5 ms offset even Flow 25 missed 429 of 1,800 intervals in
the extended phase. These fixed-order runs do not establish a general
performance ranking. The parser tags these runs with `synthetic_fp16=1`.

## 1. Prepare the local graph and build tools

1. Use Linux or WSL with Bash, a C99 compiler, Python 3, Vulkan headers,
   `glslangValidator` and `spirv-val`. For host GPU checks, use a Vulkan
   compute driver such as lavapipe. For PS5 builds, prepare the toolchain
   and RADV build described in [Building PS5 RADV](ps5-radv.md).
2. With an authorized copy of Lossless Scaling, prepare the matching FGNG
   conversion kit and Flow 50 pack using the [pinned kit instructions and
   hashes](../games/present/lsfg4.md#private-reproduction). Retain the kit's
   `work/ngs`, `work/spv`, `data` and `tools/ngpack.py`. The lab build
   derives the smaller packs from that inventory and checks them before
   compiling the embedded Vulkan graph. See the [Flow 33 build notes](../games/present/surface14.md#reproduction).
3. Keep the kit and all generated graph packs, embedded shader headers,
   binaries containing those shaders, private captures and raw logs local.
   Set paths in your shell and choose fresh build directories.

```sh
export OF_NGP_KIT=/path/to/prepared-kit
export VULKAN_INCLUDE=/path/to/include
export PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
```

`VULKAN_INCLUDE` contains the `vulkan/` directory. The PS5 SDK path contains
`bin/prospero-clang`. Use the Vulkan headers and library appropriate to the
host or console build you are running.

## 2. Establish a working Sponza baseline

Prepare `scene-v4.bin` from the material [Sponza scene and credits](../games/sponza/README.md#local-build).
The two-device host check needs a Vulkan driver with
`VK_EXT_external_memory_host` to share the packed color slots. The live
baseline reads frames rendered by homebrew Sponza and requires no game
recordings.

```sh
export SCENE_BIN="$PWD/build/sponza/scene-v4.bin"
export CREDITS_DIR=/path/to/SponzaNew
export PS5_VULKAN=/path/to/PS5_Vulkan

bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench41

OF_SURFACE41=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" build/lsfg-sponza-live
```

Use the resulting local Sponza test title on a PS5 homebrew test console
with fixed 60 Hz SDR output. Run one title at a time. Capture its PresentLab
log from launch through exit, confirm the build 41 marker and blank flip,
then parse the complete log.

```sh
python3 -B games/present/analyze_lab9.py --lab41 < viewer.log > lab41.csv
```

The host check uses simulated display events. The [Lab 41 PS5 measurements](../games/present/ogm/live41.md)
use VideoOut flip confirmations. Compare GPU work through fence completion,
confirmed intervals, late flips, scene artifacts and real-frame age with a
real-only run using the same source and display settings.

## 3. Connect a renderer you control

Use the [OGM adapter](../games/present/ogm/ogm.h) and its [renderer contract](../games/present/ogm/README.md#renderer-contract)
as the reference for integrating an owner-local Vulkan renderer.

1. **Set up the stream.** Keep one serialized generation stream and graph
   executor on the renderer's device. Connect the graph's record,
   completion and reset operations to the [generation interface](adapter.md).
   Display a real seed. Give each uninterrupted stream a nonzero session ID
   and each frame a consecutive 64-bit sequence number.
2. **Lease final color.** Resolve MSAA and supply a 1920 × 1080 or
   3840 × 2160 `VK_FORMAT_B8G8R8A8_SRGB` 2D image at mip zero and layer zero.
   Create it with transfer-source usage, make the renderer writes visible,
   and transition it to `VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL`. If the
   renderer already produces ready packed color, the [packed buffer
   contract](../games/present/lab34/README.md#what-the-elf-can-do) uses
   tightly packed rows of `width * 4` bytes instead. Keep the renderer's
   images and Vulkan handles in the owning process.
3. **Record the midpoint.** For the image route, stage the seed into packed
   storage once and use `ogm_record` for subsequent endpoints. Use distinct
   `TRANSFER_DST | STORAGE` buffers for the two packed endpoints and a
   separate 1080p tiled storage target for the midpoint. Keep allocations
   disjoint. A separate static HUD can be applied after generation using
   the [optional HUD pass](../games/present/lab34/README.md#static-hud-experiment).
4. **Submit and confirm.** Submit a successful recording and wait for its
   fence before calling `of_generation_finish` with success. Present the
   midpoint, then the newer real endpoint. Confirm each flip in that order
   and report it with `ogm_presented`. Keep the new endpoint as history and
   retire the old one only after its GPU and display use ends. Release a
   scanout slot after a replacement flip retires it.
5. **Handle discontinuities.** Use real frames while seeding or recovering.
   Reset history after a cut, dropped sequence, source or format change, or
   failed submission. Discard partial recordings. Drain pending GPU and
   presentation work before reusing allocations, and start X2 again from
   a confirmed real seed. Bound fence and flip waits and verify the real-only
   path during overload and shutdown.

The [native graph experiment](../games/present/native_graph/README.md) is a
standalone AGC test with synthetic frames and its own build prerequisites.
The cooperating Vulkan example above uses the Vulkan executor.

## 4. Prepare the ViceTuner integration

The [Lab 42 cooperative adapter](../games/present/lab42/README.md) defines the
handoff for an owner that can supply resolved images and confirm presentation.
Build that adapter and its session probe with the same kit and Vulkan headers.
With the project's original authorized [Lab 32 replay inputs](../games/present/surface32.md#reproduction),
set `OF_REPLAY_DIR` to the directory containing `clip0.bgra` and `clip1.bgra`
to run the additional Vulkan host check.

```sh
OF_SURFACE42=1 bash games/present/lab34/build.sh build/lsfg-lab42
bash games/present/lab42/check.sh build/lsfg-lab42
```

The build emits `libopenframe42.a` for the renderer owner and `OpenFrame42.elf`
for the session probe. First verify that the cooperating owner can lease two
consecutive ready frames from one session, submit and retire the midpoint,
and confirm the midpoint and real image on that owner's presentation path.
Once the owner implements that contract, compare real-only and X2 under
matched workloads and exercise cut, timeout and teardown behavior.

GTA VI replay passed on PS5 with the game closed. The foreground probe found
zero offers in its PS5 test window. The live ViceTuner handoff still requires
a cooperating renderer endpoint with image readiness, resource lifetime and
display confirmation. [Current integration checkpoint](../games/present/README.md#lab-44--rage-integration-checkpoint)
