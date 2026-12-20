# Experimental PS5 RADV probe

## Decision and limits

Use the RADV path of [PS5_Vulkan at 7f492b4](https://github.com/mihawk-99/PS5_Vulkan/tree/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc)
for the first standalone experiment. Our [classic modules](fsr31-reference.md)
target Vulkan 1.2. Upstream reports 1.1 for ps5vk and 1.4 for RADV and
documents [remaining conformance work](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/docs/CTS_GAPS.md).
Upstream routes compute and transfer through the graphics ring. Do not
infer concurrent execution, platform conformance or game compatibility.

The standalone probe targets Vulkan 1.4 and keeps Vulkan 1.2 as the device
minimum. It runs synthetic optical flow, scene detection, two temporal
reconstruction modes and both Frame Generation paths offscreen.
The [native display probe](#native-display-probe) presents synthetic output.
The portable library reports bypass only. The optional native archive
offers a fixed FP32 profile for the [Drift Gate replay](drift-gate.md). The standalone ELF
ran on Slim 13.60. Redistribution remains unreviewed.

## Experimental layered output

The private RADV modules under `src/radv` support independent adapters.
The [Sponza viewer](../games/sponza/README.md) exercises them without
changing the installed C API. The application owns device creation,
render targets, simulation, VideoOut slots and flip timing.

1. Supply optional R32F reactive and composition masks at render resolution.
   Use `masks.glsl` for material hints or provide application masks.
   Call `temporal_masks` after initializing the temporal images and before
   `temporal_record`. Each null image clears its input independently.
2. For 2× forward-depth FG, keep the moving rear color and coverage in
   RGBA16F and its velocity, depth and front opacity in RGBA32F. Preserve
   these values when compositing the foreground. The ordinary motion input
   carries the visible front velocity. Both velocities point to the previous
   frame in unjittered render pixels. See `layers.h` for resource lifetimes.
   Call `radv_layers_record` only after a midpoint has been generated.
   Independent midpoint maps allow motion through translucent surfaces.
   For newly exposed pixels without projected layer coverage, recover
   preserved scene color when forward depth and velocity agree. Filter
   only background samples so adjacent rear geometry cannot bleed in.
   This assumes two layers and linear motion over the sample interval.
3. Enable `VK_EXT_external_memory_host` after checking support. Register
   four adjacent 32 MiB slots in aligned direct memory for 3840×2160 SDR.
   Import with `radv_present_init`. Record each free slot once with
   `radv_present_record` before committing the frame. The shader encodes
   linear RGB to sRGB and writes tiled BGRA8. Wait for GPU completion
   before submitting flips and check the confirmed tags before reuse.
   Keep scanned and queued slots out of the next pair. Release Vulkan
   imports before unmapping the backing memory. Retain a readback path
   when import or the initial pixel comparison fails.
4. To show a HUD, populate the display-space glyph columns and colors
   in `hud.h`. Call `radv_present_hud` once before recording either slot
   of a pair. Pass a null overlay to hide it. Both images use the same
   glyph buffer and the overlay stays out of the interpolation history.
5. Use one `radv_pacing` state per stream. Set the ceiling for the active
   path and feed back the elapsed time between a real flip and submission
   of the next midpoint. Apply the bounded wait before reading controls.
   Tune the ceiling against measured headroom on the target device.

Compile `layers_map.comp`, `layers.comp` and `present.comp` with the
entry point and array names in [shaders.sh](../games/sponza/shaders.sh).
The host tests in `tests/ps5/test_layers.c` and `tests/ps5/test_present.c`
use synthetic inputs. Only a console run validates VideoOut presentation.

## Dependency review

The pins below are from the executable build recipes at the reviewed
revision. No third-party source, generated module, platform library or
probe object is installed with OpenFrame.

| Input | Evidence and decision |
| --- | --- |
| PS5_Vulkan | Its [notice](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/NOTICE.md) identifies project code and build tooling as GPL-3.0-or-later with component exceptions. Keep the title, platform tools and packaging outside this SDK. |
| PS5_Mesa | [build-radv.sh](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/tools/build-radv.sh) defaults to `1ba9874f478657ccf6da72ce55f0260164cc0bd0`. The notice cites an older release archive at `47e9eb6`. Check PROVENANCE.txt and the actual archive SHA-256 before linking. The five C files and three headers inspected in the [PS5 winsys](https://github.com/mihawk-99/PS5_Mesa/tree/1ba9874f478657ccf6da72ce55f0260164cc0bd0/src/amd/vulkan/winsys/ps5) carry MIT identifiers. The Khronos core, platform and video headers used here carry Apache-2.0 identifiers. Neither finding covers every archive member. |
| PS5_PayloadSDK | [Native setup](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/tools/setup-native-dependencies.sh) selects `b83202be73e930050e00de0f1b4d9ec46c0391bf`. The [fork bootstrap](https://github.com/mihawk-99/PS5_PayloadSDK/blob/b83202be73e930050e00de0f1b4d9ec46c0391bf/platform/tools/setup-sdk.sh) pins public v0.42 by SHA-256. Use only its FreeBSD header tree for the object check. Preserve individual BSD notices. The [platform layer](https://github.com/mihawk-99/PS5_PayloadSDK/blob/b83202be73e930050e00de0f1b4d9ec46c0391bf/platform/include/ps5platform/libc.h) carries GPL-3.0-or-later. |
| Full static link | The [link recipe](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/tools/radv-link.sh) uses the whole RADV archive, libps5platform, libc++, libc++abi, libunwind and Clang builtins. Upstream identifies LLVM components as Apache-2.0 WITH LLVM-exception. Review the linked application under the [GPL terms](https://spdx.org/licenses/GPL-3.0-or-later.html), including source and notice requirements, before any distribution. Do not label the combined application MIT-only. Keep AGC, VideoOut and other system modules on the device. |
| Build dependencies | The driver build uses Meson, Ninja, rsync, LLVM/Clang, libclc, SPIR-V translator, mesa_clc and vtn_bindgen2. The [Mesa zlib wrap](https://github.com/mihawk-99/PS5_Mesa/blob/1ba9874f478657ccf6da72ce55f0260164cc0bd0/subprojects/zlib.wrap) pins 1.3.1 separately from the title bootstrap's 1.3.2. Review both zlib notices and any wrap patches for a full build. The object check uses neither archive. |
| Shader inputs | Follow the [AMD manifest](fsr31-inputs.md) and local RGBA adaptation. The generated object embeds the SPIR-V. Keep it local. No PS5 OpenGL compiler, Zink, broker, PacBrew, test assets or package tools are needed for this check. |

## Build and check the standalone ELF

Use an isolated Linux build tree with sibling checkouts of the three
projects above. Generate the [reference modules](fsr31-reference.md) in
build/reference-a first. The local build used Ubuntu 24.04 under WSL,
LLVM, Clang and LLD 18.1.3, Meson 1.9.1 and Ninja 1.11.1. Put LLVM 18
tools first on PATH. Install the Clang builtins, LLVM and Clang development
libraries, LLVM SPIR-V translator and libclc for version 18, glslang and
SPIR-V tools, Bison, Flex, M4, pkg-config, zlib and zstd development files.
Use Node 24, Git, Make, curl, tar, Python 3 with Mako, YAML, packaging,
pycparser, setuptools and PLY. The upstream scripts fetch additional
inputs including the public SDK and zlib. Use a fresh output directory.

Build 6 requires a frozen capture from the independent host dispatcher.
From the project root, run this with the Vulkan Compose profile and a new
output file. The capture script runs the eight frames twice, checks the
reset replay and rejects non-finite values or differences before writing.
The linker pins the SHA-256 below. Preserve that file for comparisons
across builds. Different software drivers may produce different bits.

```sh
mkdir -p build/frozen
docker compose run --rm --build -v "$PWD/build/reference-a:/modules:ro" \
  -v "$PWD/build/frozen:/out" vulkan sh -ec '
    cmake -S . -B build/freeze -DOPENFRAME_FSR31_REFERENCE=ON -DBUILD_TESTING=OFF
    cmake --build build/freeze --target openframe_reference
    export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
    node tests/ps5/freeze.mjs /modules build/freeze/tests/fsr31/openframe_reference /out/temporal.bin'
```

Build the standalone reference and host probe with the Vulkan SDK
on a physical GPU with 32 or 64 lanes. The pinned FG bytes below
were produced on an RTX 3080. Use fresh capture paths. A different
device or driver can produce a different digest. Investigate such a
difference before accepting any new baseline.

```sh
set -e
cmake -S . -B build/physical -DOPENFRAME_FSR31_REFERENCE=ON -DBUILD_TESTING=ON \
  -DOPENFRAME_FSR31_MODULES="$PWD/build/reference-a"
cmake --build build/physical --target openframe_reference openframe_probe_host
runner=build/physical/tests/fsr31/openframe_reference
for i in 1 2; do
    node tests/ps5/flow.mjs build/reference-a "$runner" "build/frozen/control$i.bin"
    node tests/ps5/freeze-fg.mjs build/reference-a "$runner" "build/frozen/control$i.bin" "build/frozen/fg$i.bin"
done
cmp build/frozen/fg1.bin build/frozen/fg2.bin
sha256sum build/frozen/fg1.bin
build/physical/tests/fsr31/openframe_probe_host --fg build/frozen/fg1.bin
```

```sh
set -e
export PATH="/usr/lib/llvm-18/bin:$PATH"
work=$(mktemp -d)
checkout_pin() {
    git init "$work/$1"
    git -C "$work/$1" fetch --depth 1 "https://github.com/mihawk-99/$1.git" "$2"
    git -C "$work/$1" checkout --detach "$2"
}
checkout_pin PS5_Vulkan 7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc
checkout_pin PS5_Mesa 1ba9874f478657ccf6da72ce55f0260164cc0bd0
checkout_pin PS5_PayloadSDK b83202be73e930050e00de0f1b4d9ec46c0391bf
bash "$work/PS5_Vulkan/tools/setup-native-dependencies.sh"
bash "$work/PS5_Vulkan/tools/build-radv.sh" release
bash tests/ps5/link.sh "$work/PS5_Vulkan" build/reference-a build/ps5-radv build/frozen/temporal.bin build/frozen/fg1.bin build/amd
(cd build/ps5-radv && sha256sum -c SHA256SUMS)
```

The sixth argument is the verified AMD checkout. The script installs
the optional native SDK under the link output's `install` directory,
checks the two public headers, local archive, guide and both notices,
and verifies the archive members. The game and adapter compile against
the installed headers and external Vulkan headers. The final ELF check
requires the game, the public RADV entry points and the scheduler.

The script checks the release archive against its build provenance and
links the complete archive so weak references retain implemented functions.
LLD 18 leaves optional Mesa dispatch slots unresolved. A second link binds
only still-undefined weak names in the listed Mesa families to zero.
The pinned platform library supplies mkstemps for mkstemp. The readlink
wrapper returns ENOSYS for Mesa's Linux device name lookup. This avoids
imports from libScePosixForWebKit and libkernel_sys.

The local archive SHA-256 was
`c38fd174686071560da3c966cca3da4617dd9150ceccf3729405a0d44b974ff8`.
Two links with that archive and inventory produced identical eboot.elf
files. This checks repeatability of the link with fixed inputs. Independent
runtime builds may differ. The verifier checked the PIE symbols, entry
point, system module list and final import count (288 for builds 3 through 7). See imports.txt
for the pre-conversion names. Only AGC, AGC Driver, LibcInternal, SystemService, VideoOut
and kernel modules are expected. Static checks cannot establish that the
device resolves every import.

## Stage the local ShadowMount Plus test

The link output is an unsigned diagnostic ELF. To produce a local homebrew
folder, keep the same external checkouts and use the AMD source tree from
the shader build. The output directory must be new.

```sh
bash tests/ps5/stage.sh "$work/PS5_Vulkan" build/ps5-radv build/amd build/ps5-shadowmount
(cd build/ps5-shadowmount && sha256sum -c SHA256SUMS)
```

The script uses the pinned PS5_Vulkan homebrew SELF tool, checks the
rebuilt clean-room libc.prx against the upstream digest and inspects both
containers. Extraction preserves all loadable bytes. The verifier accepts
only the known zero-filled final 24-byte non-loadable SIE build ID note
as a difference. This is a local homebrew build without Sony certification.
The notices are for local review. Redistribution remains unapproved.

The [VulkanTemplate title generator](https://github.com/mihawk-99/PS5_VulkanTemplate/blob/main/ps5/tools/new-title.py)
informed the title identity and 512×512 launcher icon. The probe retains
the RADV smoke test's default video and memory settings. All shaders are
embedded. The title has no menu and exits after logging.

For a single file, use exfatprogs 1.2.2 and Python FATtools 1.1.23.

```sh
bash tests/ps5/image.sh build/ps5-shadowmount
```

This creates a new 64 MiB file with 512-byte sectors and 64 KiB clusters.
The script reads the files back, compares the trees and checks the filesystem
and staged hashes. Filesystem timestamps and volume IDs can vary. Copy only
`OpenFrame-RADV-PPSA99317.exfat` into the scan root with the title stopped.
Wait for the mount to refresh before starting the application.

Alternatively use the entire `homebrew/PPSA99317` folder. Confirm this experimental ID
is unused on the target. The [ShadowMount Plus layout](https://github.com/PSBrew/ShadowMountPlus/blob/main/README.md)
places the title directory directly under a configured scan root such as
`/data/homebrew`. Its root contains eboot.bin, sce_sys/param.json,
sce_sys/icon0.png, sce_module/libc.prx and notices. Keep the ZIP and
inspection reports outside the scan root.

### PS5 Slim 13.60 acceptance check

Capture kernel logs before launching
OpenFrame RADV Probe. Record model, system version, ShadowMount Plus version,
SHA256SUMS and all [OpenFrame] log lines. Require the startup message,
the device and capability report, the selected sync path and functional=PASS
with pipelines=49 and pixels=1024. Check fgParity separately. REJECT
blocks qualification even after a successful functional run. Save the first failure before retrying.
Missing output or a timeout is inconclusive. Display remains untested even
on success. Repeat on each model before making hardware claims.

### Slim 13.60 hardware result

On 2026-12-18 two launches of build 3 via ShadowMount Plus and Prospero
Manager passed on a Slim reported as 13.60. The ShadowMount version was
not recorded. Image SHA-256 was
`c5aca2e7cec0f430c4e1bb36dc920f50b131f8055624ec1aca236a930a868f31`.
An initial launch request immediately after replacement returned
`0x80940033` before startup. Both subsequent runs reported RADV NAVI21,
Vulkan 1.4.354, driver 109060096, queue family 0, 64 valid timestamp bits,
subgroup size 64, core Synchronization2 and zero missing feature and subgroup
masks. All 49 pipelines compiled. The 1,024 synthetic R32_UINT words matched
the expected little-endian pattern `36 00 00 00 b6 00 00 00 12 00 00 00 00 00 00 00`
repeated 256 times. PASS requires every comparison. The logged expected
and observed values are the last word (both zero). No display access was
attempted and no GPU time was measured.

Returning from main and calling _exit directly each led to SIGSYS after
PASS. Build 3 requests shell termination via sceSystemServiceLoadExec
and waits, following the [native exit pattern](https://github.com/morpheus302/PS5_Grapnel/blob/main/docs/ps5-port.md).
Require a matching process exit event without a crash and an empty running
title ID. Both runs met these checks. If the request fails, close the
diagnostic from the shell. A PASS alone does not verify shutdown.

### Build 4 resource checks

The private C99 backend in `src/radv/pass.c` borrows the device. Each pass
owns its pipeline, layouts, descriptor pool and set. The caller supplies
resources in reflected binding order, transitions images before use and
waits for completion before rebinding or retiring them. The inventory
generator checks the pinned source manifest, binary bindings, workgroup,
layout and sampled scalar class digests. The diagnostic uses separate
32×32 images, host-visible buffers and nearest clamp samplers. Runtime-sized
storage buffers use 4 KiB placeholders. Only luma ran compute in build 4. The other
sets test binding compatibility without assuming effect-specific extents,
history, sampler policies or content.

Both host and console replace the pipeline creation and memory allocation
functions one at a time with failing callbacks. The driver creates the
preceding objects and destroys them during rollback. Require zero tracked
objects after each fault and each pass. Reject missing slots, a wrong
storage format and a short constant buffer before updating the luma set.
Run the optional host CTest with Khronos validation to detect leaked Vulkan
objects independently of the backend counter.

On 2026-12-18 two launches on the same Slim 13.60 configuration reported
`sets=49 slots=414 rollback=2 live=0`, 49 pipelines, core synchronization,
1,024 matching pixels and clean shell exit. The verified exFAT SHA-256 was
`c5bb72c4787ee994729b838343a201bfaea99ec58f9e16d4f16bac5ab6830a42`.
These checks cover synthetic inputs and injected errors. They do not
measure driver memory consumption or qualify presentation.

### Build 5 temporal reconstruction

The private [temporal backend](../src/radv/temporal.c) executes seven
classic FP32 forward-depth passes per real frame. It prepares inputs,
builds the luma and shading-change pyramids, computes shading change,
prepares reactivity, estimates luma instability and accumulates color.
The six shading mip views share one image. Linear clamp sampling replaces
the previous placeholder sampler. A single queue orders dependent passes.
Reuse a context only after fence completion. Commit swaps luma, accumulation,
luma history and internal color and saves previous jitter and pre-exposure.
Reset clears history and initializes frame info. Recreate on size change.

The current path accepts render dimensions divisible by 64, display
dimensions at least as large and up to 4096 per axis. Only the two sizes
below were exercised. The harness uploads linear RGBA32F, forward R32F
device depth and current-to-previous RG32F motion in render pixels.
The backend scales motion by reciprocal render extent. Motion excludes
jitter. Supply current jitter in render pixels, with no motion jitter
cancellation. Pre-exposure uses the current/previous ratio, or one on
reset. A separate 1×1 RG32F image carries manual exposure. Supply both
reactive and transparency/composition masks as R32F, clearing absent masks
to zero. Reconstructed nearest depth starts at the float bit pattern for
one. The synthetic sequence uses zero jitter and masks, unit exposure and
pre-exposure, 16 ms steps, near/far 1 and 100 and 90° vertical FOV.

The [host scheduler](../tests/fsr31/sequence.mjs) generates the expected
shader order, grids and constant bytes independently of the C scheduler.
The probe compares each recorded dispatch against that trace. It reads
back four RGBA32F images and checks finite values, contrast and change
between frames. The 1,024-pixel counter still refers to the luma test.
Run `fsr31_temporal` with the [optional Vulkan tests](fsr31-reference.md)
to compare every output channel with the host reference at absolute
tolerance 0.00001. The maximum observed error was zero on llvmpipe.

On 2026-12-18, two launches on Slim 13.60 with RADV 1.4.354 and core
Synchronization2 each completed 28 dispatches, matched all trace records,
released all tracked objects and exited cleanly. An earlier request
returned 0x80940033 before application startup. The verified image SHA-256
was `3bc04c64454d3d816dc16e1c49dc289604dd5335015a73fe0453e95d60fc91c2`.

| Synthetic mode | Render → display | PS5 frame hashes | llvmpipe frame hashes |
| --- | --- | --- | --- |
| Native AA | 64×64 → 64×64 | bfae2206, 124c6187 | 3c5d7a8b, 8b4d385e |
| Temporal upscale | 64×64 → 128×128 | 2a230a53, b2f2a47f | bb7c43bb, 297a7daa |

Hashes use XOR and multiplication by 16777619 per 32-bit word starting
at 2166136261. They repeated on PS5 but differed across devices. The
hashes cannot quantify pixel error. Build 6 adds the direct comparison.

### Build 6 pixel and allocation results

On 2026-12-18 two launches on PS5 Slim 13.60 with RADV NAVI21 1.4.354,
core Synchronization2 and the same pinned modules produced identical logs
for all eight frames and 56 passes. Both processes exited cleanly.

- Frozen llvmpipe RGBA32F SHA-256 `822c403644982e8e01ab630fd80b055cbe049577251ae81472bd3b0fa2fe538c`
- PS5 exFAT SHA-256 `b65021e95abd3b8a5f0bae86de7265a98a4636eccf38ab785dc4414b6fac6e5c`

The [extended fixture](../tests/fsr31/sequence.mjs) preserves the first
two synthetic frames from build 5. The moving foreground uncovers a
one-pixel line. Frame 3 pans the camera by two render pixels while the
object continues moving. Frame 4 resets populated history and repeats
frame 1. Its output hash must match frame 1 within each mode.

The title compares all four channels of each final image on the console.
Count a pixel once if any component exceeds the existing absolute limit
of 1e-5. Reject invalid values and report failure for any pixel outside
tolerance. The [comparison](../tests/ps5/metrics.h) uses double precision
for the differences and sum. Divide maxE12 and meanE12 by 1e12 to recover
the logged errors. The mean covers all components including alpha.
The separate pixels=1024 log field covers the original luma test only.

| Mode | Frame | PS5 hash | Max absolute error | Mean absolute error | Failed pixels |
| --- | ---: | --- | ---: | ---: | ---: |
| Native AA | 1 | bfae2206 | 1.19209e-7 | 8.165e-9 | 0 |
| Native AA | 2 | 124c6187 | 5.96046e-7 | 1.3661e-8 | 0 |
| Native AA | 3 | c38d64ac | 6.55651e-7 | 1.9271e-8 | 0 |
| Native AA | 4 | bfae2206 | 1.19209e-7 | 8.165e-9 | 0 |
| Upscale | 1 | 2a230a53 | 1.19209e-7 | 8.142e-9 | 0 |
| Upscale | 2 | b2f2a47f | 1.549721e-6 | 1.4033e-8 | 0 |
| Upscale | 3 | 5cb4ce13 | 1.430511e-6 | 1.6027e-8 | 0 |
| Upscale | 4 | 2a230a53 | 1.19209e-7 | 8.142e-9 | 0 |

| Mode | Pixels per run | Peak allocated bytes | Excluding staging |
| --- | ---: | ---: | ---: |
| Native AA 64×64 | 16,384 | 1,152,448 | 742,848 |
| Upscale 64×64 to 128×128 | 65,536 | 1,791,424 | 1,381,824 |

Track the sum of live successful backend vkAllocateMemory requests,
including resource alignment and the shared 409,600-byte transfer buffer.
Reset the peak at each mode boundary and check that only staging remains
after retiring the mode. All tracked allocations returned to zero. This
excludes driver-private memory, executable data, CPU memory and other
processes. These small offscreen tests establish neither production-size
memory costs nor presentation, performance or game compatibility.

### Build 7 optical flow and scene detection

The private [flow context](../src/radv/flow.c) takes one real RGBA32F
image per submission. Its seven AMD kernels issue 24 dispatches per frame.
Prepare luma, build the pyramid, count regional histograms and compute
divergence. Search and filter from level 6 down to level 0, scaling each
coarse result into the next search except at level 0. Each level uses
separate descriptors and a 32-byte constant buffer. Commands share a
queue with barriers between dependent passes. Swap current and previous
luma only after completion. Reset clears the previous histogram, scene
history and previous luma. Input axes must be positive multiples of 64
up to 4096. Only the 128×128 synthetic fixture was exercised here.

| Resource | Format | Extent in the test |
| --- | --- | --- |
| Current and previous luma | R32_UINT | Square sides 128, 64, 32, 16, 8, 4, 2 |
| Search and filtered vectors | RG32_SINT | Square sides 16, 8, 4, 2, 1, 1, 1, one vector per 8×8 block rounded up |
| Current and previous histograms | R32_UINT and R32_SFLOAT | 2304×1 each, nine regions of 256 bins |
| Divergence scratch and scene output | R32_UINT | 3×1 each |

The scene output stores float score bits, a rolling decision bitfield
and a completion counter. The shader inserts one bit for a score strictly
above 0.45. Flow is suppressed for zero-based indices 0 through 5 and
while any of the four low bits is set. The fixture shifts a patterned
image right four pixels at index 6, switches luminance bands at 7 and
shifts the new pattern at 11. Require zero motion while suppressed and
a majority of (-4, 0) vectors at both shifts on 32- or 64-lane devices.

The inventory generator runs the independent host scheduler and records
the shader, level, grid and 102 descriptor entries across 24 steps.
The probe checks binding number, type, resource identity, format and
dimensions before submission. Run the independent numerical control on
a physical GPU with 32- or 64-lane subgroups using
`node tests/ps5/flow.mjs build/reference-a path/to/openframe_reference`.
The pinned AMD SAD reduction handles one 64-lane wave or two 32-lane
waves. Eight-lane llvmpipe missed motion and the cut in this fixture.
Its CTest coverage is limited to recording, binding, readback and state
consistency for flow. It cannot qualify the numerical flow controls.

Two PS5 Slim 13.60 runs on 2026-12-18 produced identical OpenFrame logs
and clean exits with RADV 1.4.354, 64-lane subgroups and core synchronization.
The exFAT SHA-256 was
`be5e05051026c5403c086dd523666953a4e15311784cc1fc794ca2895c15a521`.
Both runs passed all 288 flow dispatches, the binding and extent checks
and the build 6 reconstruction controls. Peak live Vulkan allocation
for flow was 930,016 bytes including 409,600 bytes of staging. The
counter returned to zero after cleanup.

| Frame index | PS5 score | RTX 3080 score | History (hex) | Moving blocks | Exact (-4, 0) |
| --- | ---: | ---: | --- | ---: | ---: |
| 0–5 | 0 | 0 | 0 | 0 | 0 |
| 6 | 0.000470 | 0.001765 | 0 | 252 | 245 |
| 7 | 0.994710 | 0.998589 | 1 | 0 | 0 |
| 8–10 | 0 | 0 | 2, 4, 8 | 0 | 0 |
| 11 | 0.000470 | 0.002396 | 10 | 252 | 245 |

The RTX 3080 native schedule and independent host dispatcher agreed
at the logged precision. History and vector counts agreed with PS5.
The largest score difference was 0.003879 at the cut, above the host
optical flow float tolerance of 1e-6. The scene score is carried as
packed bits, which would also fail exact comparison. Keep numerical
parity unqualified. These controls cover the decision and motion
response only. Full vector fields, both FG paths and intermediate
resources still require frozen comparisons.

### Build 8 Frame Generation

The private [generation context](../src/radv/generation.c) implements
the forward-depth FP32 profile from the host sequence. Each context
owns one view and accepts one real frame at a time. The caller initializes
the images once, then uploads the inputs in GENERAL on the compute queue.
The fixed synthetic input contract is as follows.

- External mode takes a HUD-free, linear RGBA32F real image at 128×128
  in OF_COLOR. Supply matching 64×64 R32F device depth in FG_DEPTH and
  RG32F unjittered motion in FG_MOTION, in render pixels from current
  to previous. All three inputs must describe the same real frame.
  The fixture expands each render pixel to a 2×2 block to reproduce
  the external display image. This path creates no temporal context.
- Combined mode takes the same render data and a 64×64 color image,
  with zero reactive and composition masks. One seven-pass temporal
  reconstruction produces the real endpoint. A GPU copy feeds flow and
  interpolation without a second upscale.
- Both paths assume zero jitter, forward depth, near/far 1 and 100,
  tangent of half the vertical field of view 1, unit exposure and
  pre-exposure, 16 ms frame time, no distortion and no overlay.
  Advance positive real IDs consecutively or signal reset across a gap.
  Wait for the fence before committing and reusing the images. Discard
  the context after a submission failure.

Each real frame runs reconstruct-and-dilate once, 24 flow dispatches
and setup. The first frame and explicit reset seed history. Eligible
pairs also reconstruct intermediate depth, compute game and optical
motion fields, build the game field pyramid, classify disocclusion,
interpolate, build the color pyramid and inpaint. Only real color and
luma rotate into history. The separate output uses RGB with an unused
fourth lane and a separate inpainting mask.

The C probe checks the FI shader sequence, group dimensions and 192-byte
constants against the host scheduler. It tests duplicate and pending
submissions, tracks real image handles across two consecutive pairs,
checks the GPU frame counter through reset and reads back both endpoints
and generated RGB. Each intermediate must have finite, non-flat RGB
and differ from each endpoint by more than 1e-4 in at least one channel.
The third frame adds a two-pixel pan. The final frame resets history.

The verified build 8 exFAT SHA-256 was
`a351bd3722544da167b27daa6d520e3969b5c18535d7644c6927182651dd530f`.
Two runs on Slim 13.60 with RADV Vulkan 1.4.354 and core Synchronization2
produced identical probe logs and normal title exits. Each mode completed
four real inputs, four preparations, 24 FI dispatches including preparation
and setup, and two generated images. No tracked Vulkan objects remained.

| Mode | Upscales | PS5 RGB hashes | RTX 3080 RGB hashes | PS5 peak bytes |
| --- | ---: | --- | --- | ---: |
| External | 0 | `09cfa7f9`, `15b9c7bd` | `09cfa7f9`, `15b9c7bd` | 2,260,544 |
| Combined | 4 | `91e15b70`, `3b02e3e1` | `3499b4cb`, `d5cf1605` | 3,593,216 |

Peaks cover tracked Vulkan resource allocations including the FG staging
buffer (786,496 requested bytes). Hashes fold RGB float words with FNV-1a
multiplication. They detect changes but cannot bound error. The combined
hashes differ across devices. Both paths still need frozen comparisons
in task 4.6. These short pairs run during optical flow warm-up. Active
motion and scene cuts are exercised separately in the build 7 sequence.
Presentation, timing and game integration remain untested.

### Build 9 frozen Frame Generation comparison

The independent RTX 3080 dispatcher produced two identical 4,231,136-byte
captures (SHA-256 `549368a9409d91122ce8f6cdc0d217ce6022e2c1e85909487d9cff6c6d412517`).
The first 12 records contain 16×16 signed vector pairs and three scene
words per frame for the active motion and cut control. Each FG path then
has 102 records across four real frames, including two generated images.
Each record prefixes its little-endian payload with nine uint32 values
(mode, real ID, reset, pass, binding, width, height, channels and policy).
The capture includes the filtered vector field and scene words at setup,
all FI storage images, both inpainting pyramids, counters, RGB before and
after inpainting and both mask snapshots. Snapshots use a 2 MiB staging
allocation and a barrier before each copy. The fourth output lane alone
is padding. The shader and group order and FI constants remain checked
against the host scheduler.

Use the [frozen policy](fsr31-reference.md) unchanged. Check integer words
exactly, including packed scores and cut histories. FI floats must be finite
with absolute error at most 1e-5. A failed shared control blocks both modes.
Local results cover the two warm-up pairs separately. A passing functional
test only records successful execution and structural checks.

Pass indices 0 through 9 follow [the native schedule](../src/radv/generation.c).
A diff identifies the frame, pass, descriptor binding, failing pixels and
worst word offset. Setup bindings 0 and 1 in the capture identify flow and
scene data. Integer error is binary. Float maxima and mean absolute RGB
errors are logged in units of 1e-12. The packed score also has a decoded
absolute error diagnostic in units of 1e-9.

On the physical host, both modes matched all 204 records and the control.
Flipping one vector bit and corrupting the first mode ID in separate copies
both produced failures. An earlier dry run revealed that the extended
external sequence omitted the third frame's two-pixel pan in display color.
The fixture now applies the same pan to color, depth and motion. The original
two-frame inputs are unchanged.

The verified build 9 exFAT SHA-256 was
`c7e393144c2eec6cfd88a90e8c646ee271c91ebdcf45f88da2329f58b090fc08`.
Two PS5 Slim 13.60 runs on RADV Vulkan 1.4.354 with core Synchronization2
returned identical probe logs and normal exits. Both returned functional=PASS
and fgParity=REJECT with zero tracked objects left live.

| Sequence | Exact vector pairs | Packed score failures | Maximum score delta | Cut history failures |
| --- | ---: | ---: | ---: | ---: |
| Motion and cut control | 3,072 / 3,072 | 3 / 12 | 0.003879011 | 0 |
| External | 1,024 / 1,024 | 2 / 4 | 0.121413000 | 0 |
| Combined | 1,024 / 1,024 | 2 / 4 | 0.070101008 | 0 |

| Mode | Final pixels outside tolerance | Maximum absolute RGB error | Mean absolute RGB error | Peak bytes | Qualification |
| --- | ---: | ---: | ---: | ---: | --- |
| External | 0 / 32,768 | 0 | 0 | 3,571,200 | Rejected |
| Combined | 0 / 32,768 | 0.000002384186 | 0.000000014854 | 4,903,872 | Rejected |

The only failing FG records in each mode were the scene score at setup
(pass 1, binding 1, word 0) on real IDs 2 and 3. The other 100 records
per mode passed, including masks, counters and intermediate images.
The separate active control differed at zero-based indices 6, 7 and 11.
The score differences did not change these cut decisions. They could
matter near the threshold. Build 9 remains rejected. See the subsequent
investigation and retest below. The public adapter remains bypass-only.
No gameplay or presentation was measured.

### Synchronized scene detection

Build 9's rejected baseline came from a broken reduction on the reference
device. Feeding the same synthetic histograms directly to the divergence
shader on the RTX 3080 reproduced the three active-control scores. The
first tile's probabilities summed to 2.766663 instead of one. Running just
the central shift still failed normalization. Adding workgroup barriers
after the 32, 16, 8, 4 and 2 lane steps in both reductions fixed it without
changing the inputs. Only the divergence module changed out of 49.
The shader generator applies the edit to a temporary copy after verifying
the original header. Build 10 checks all 180 tile sums across
the control and both FG paths. A corrupted bin is a negative control.

Two independent generations and RTX captures yielded
`d1000e3fd0991aa28e77872bcf955e3484e330743a6bf0164b760036d47ff4d2`.
Comparing all 4,231,136 bytes with the preserved build 9 capture identified
exactly seven changed uint32 words. All seven are packed scene scores.
The corrected native RTX run still rejects the old reference and matches
the synchronized reference. The active control reports 0.000470, 0.994710
and 0.000470 at indices 6, 7 and 11. The 180 tile sums differed from one
by at most 9.19e-8 on that host. No comparison tolerances changed.

Build 10 exFAT SHA-256 was `78f0dbd451c6064b79937a61ebbf59d991e1d487b3af20113f83c38e23ef6951`.
On PS5 the active control then matched exactly and all 180 histograms
passed. Two packed scores still differed, by two millionths on external
ID 3 and approximately one millionth on combined ID 2. Both modes stayed
rejected. The external synthetic input has two regions with a scaled
double-precision contribution of 180.99678 before truncation. A small
change in FP32 evaluation can move both across the next integer boundary.

### Build 11 scene score parity

Build 11 uses the [synchronized shifts and stable FP32 helpers](fsr31-reference.md).
With the new math and the old three-group shift schedule, the software
device produced 0.388057 for an extreme cut whose double-precision control
gave 0.999927. Making each group own its tile through all three shifts
eliminated that failure. A full RTX replay matched the two previous
stable-math captures byte for byte after this scheduling change.

Frozen FG SHA-256 is `c1fffe3f3c856c2fd0e3f88190f14412c1f0f66eac3943d0e33d655bb7610e64`.
Against build 9 only the same seven score words changed. The confirmed
exFAT SHA-256 is `ba58fc3e7e117edeaf871f8f6ece3386a2fe53745bd7aac1bbfd7488555c8ca1`.

Two PS5 Slim 13.60 runs using RADV 1.4.354, subgroup 64 and core
Synchronization2 produced identical probe logs. Both reported functional=PASS
and fgParity=PASS, zero live tracked objects and normal process exits.
The checks covered 216 histograms (12 active-control frames, four
threshold-control frames and eight FG inputs, each with nine regions).
The maximum absolute normalization error was 1.47556e-7. Changing 321
of 1,848 samples per region from bin 40 to 180 produced 0.449370 and
no cut. Changing 322 produced 0.450702 and a cut. Each test starts
with an explicit reset and a dark frame.

| Sequence | Exact vectors | Score failures | History or counter failures | FI and flow records passed | Final RGB pixels within 1e-5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Active control | 3,072 | 0 | 0 | n/a | n/a |
| External | 1,024 | 0 | 0 | 102 / 102 | 32,768 / 32,768 |
| Combined | 1,024 | 0 | 0 | 102 / 102 | 32,768 / 32,768 |

Final images and tracked allocation peaks matched the build 9 results.
The maximum RGB error remained zero externally and 0.000002384186 in
combined mode. This qualifies the synthetic offscreen comparisons only.
The extra synchronization and FP32 operations have no measured frame
cost yet. Build 11 did not test presentation, sustained gameplay or arbitrary inputs.

## Native display probe

The local title also compiles the C scheduler and validator with
`tests/ps5/video.c`. The portable install has no dependency on VideoOut.
The adapter takes private FP32 snapshots of the actual 128×128 RADV outputs
after fence completion and host invalidation. It uses synthetic handles for
the input metadata. Its record callback checks scheduling, without issuing
a second dispatch. The fallback comes from a separate CPU expansion of
the original 64×64 scene. This tests presentation after readback, without
a game renderer or direct presentation from Vulkan images.

The CPU expands scene pixels 8× into a centered square on 1920×1080 SDR
BGRA8 surfaces. It adds a single opaque cyan marker at (480, 60) with
dimensions 192×24. The diagnostic uses three 16 MiB direct-memory slots
and the 64 KiB tile layout described by the pinned PS5_Vulkan renderer.
It checks the tile permutation before registration. Each shown flip must
report its own argument through VideoOut before the next flip. Readback
checks every marker pixel and its one-pixel border on that buffer using
the same tile mapping. This does not verify physical panel output.

Each job reserves a real target 240 ms ahead. The adapter stages up to
two surfaces and arms one flip at a time. A generated flip retires before
the real flip. The real flip is armed just before submitting the next
RADV command buffer, except at the end of each mode. An overlap counts
only when VideoOut reports a pending flip and the following fence query
returns VK_NOT_READY. The probe checks reset and destruction are blocked
during every job. It rotates buffers without writing the displayed one.
Logged delay includes polling and CPU checks. These deliberately slow
intervals do not measure gameplay frame rate.

| Real ID | Mode | Control | Expected display | Staged slots |
| --- | --- | --- | --- | --- |
| 1 | External | First | Real | 1 |
| 2 | External | Pair | Generated, real | 2 |
| 3 | External | Delay submission 160 ms | Real | 1 |
| 4 | External | Reset | Real | 1 |
| 5 | Combined | Switch | Real | 1 |
| 6 | Combined | Pair | Generated, real | 2 |
| 7 | Combined | Inject failed completion | Original | 1 |
| 8 | Combined | Reset | Real | 1 |

Build 12 on Slim 13.60 displayed all ten images but failed teardown.
Unregister returned busy (0x80290009) while the last buffer was displayed.

Build 13 first submits a blank flip and waits for argument 100. Two
runs on Slim 13.60 with RADV Vulkan 1.4.354 confirmed that marker after
arguments 1 through 10 in the order listed above. Unregister, close,
unmap and direct-memory release all returned zero. Both processes exited
normally. Each run passed the following checks.

- Ten shown flips, ten matching 4,608-pixel markers and clear borders.
- One intentional missed midpoint and one injected failure with original
  fallback. No other slots missed. Peak staged depth was two.
- Four history starts including first use, both resets and the switch.
  Eight jobs blocked early retirement. Two pending real flips overlapped
  outstanding GPU submissions.
- Target to observation ranges of 2,285–6,150 µs and 2,244–6,176 µs
  respectively. Both compute and FG parity gates passed.

## Reproduce the object check

Use Node 24 to [generate modules](fsr31-reference.md) in build/reference-a.
On Linux with Git, tar and LLVM 18, start from the project root and use a
fresh build directory. The Git archives preserve the SDK's header symlinks.

```sh
mkdir -p build/native-check
node tests/ps5/inventory.mjs build/reference-a build/native-check/inventory.h
git init build/native-check/mesa
git -C build/native-check/mesa remote add origin https://github.com/mihawk-99/PS5_Mesa.git
git -C build/native-check/mesa fetch --depth 1 --filter=blob:none origin 1ba9874f478657ccf6da72ce55f0260164cc0bd0
git -C build/native-check/mesa archive FETCH_HEAD include/vulkan include/vk_video | tar -x -C build/native-check
git init build/native-check/sdk
git -C build/native-check/sdk fetch --depth 1 https://github.com/mihawk-99/PS5_PayloadSDK.git b83202be73e930050e00de0f1b4d9ec46c0391bf
git -C build/native-check/sdk archive FETCH_HEAD include/freebsd | tar -x -C build/native-check
cd build/native-check
clang-18 -target x86_64-sie-ps5 -std=c99 -O2 -Wall -Wextra -Werror \
  -ffreestanding -nostdinc -fvisibility-nodllstorageclass=default \
  -fno-stack-protector -fno-plt -femulated-tls -fdenormal-fp-math=ieee \
  -isystem include/freebsd -Iinclude -I. -c ../../tests/ps5/native.c ../../tests/ps5/probe.c \
  ../../tests/ps5/readback.c ../../tests/ps5/reconstruction.c ../../src/radv/pass.c \
  ../../src/radv/temporal.c ../../src/radv/flow.c ../../src/radv/generation.c
ld.lld-18 -r probe.o native.o readback.o reconstruction.o pass.o temporal.o flow.o generation.o -o openframe-radv.o
llvm-nm-18 -u openframe-radv.o
```

The relocatable object check left memcmp, memcpy, memset, strcmp,
probe_output and vk_icdGetInstanceProcAddr
unresolved. A separately reviewed standalone title supplies these at link
time. Call `probe_ps5_radv(&report)` after platform initialization. Record
the return value, stage, failing shader, Vulkan result, device and driver,
queue family, timestamp bits, subgroup size, missing features and pipeline
count. Include application_api, sync, pixels_checked, expected and observed.
On mismatch, pixels_checked is the zero-based index of the first failure.
Stop on any failure. The entry uses the first physical device and
the first compute family among the first 32 families.

## Synchronization and readback

Build the diagnostic with Vulkan 1.3 or newer headers. The application
requests 1.4 with VK_MAKE_API_VERSION. The inventory generator checks the
Vulkan 1.2 compiler target and rejects SPIR-V newer than 1.5. The borrowed
instance entry takes the application's actual declared API version.

| Available path | Selection | Barrier and submission |
| --- | --- | --- |
| PROBE_CORE | Application and device both at least 1.3, synchronization2 enabled | vkCmdPipelineBarrier2 and vkQueueSubmit2 |
| PROBE_KHR | 1.2 path with VK_KHR_synchronization2 advertised and enabled, synchronization2 enabled | KHR aliases of both commands |
| PROBE_LEGACY | No feature, no applicable extension or either modern function missing | vkCmdPipelineBarrier and vkQueueSubmit |

The [Khronos extension description](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_synchronization2.html)
documents promotion in 1.3. Failed extension enumeration, including a list
larger than the 512-entry probe buffer, stops the check. A failed submission
is never retried on another path.

The input repeats red, green, blue and black across a synthetic 32×32
RGBA32F texture. The probe uploads the texture, dispatches one workgroup
of the pinned luma shader and copies the R32_UINT result back to the host.
Both synchronization paths order upload, compute, copy and host access.
The probe flushes mapped writes, waits on a completion fence and invalidates
the mapped range before reading. Require all 1,024 words to repeat
54, 182, 18 and 0 in order. A passing readback covers this pass only.

## Scope of verification

The generator checks the reviewed descriptor layout digest, module hashes,
entry point, workgroup dimensions and SPIR-V capabilities. The runtime
requires compute subgroup basic, arithmetic and quad operations, extended
storage formats, and sampled, storage and transfer access to R32F, RG32F,
RGBA32F, R32_UINT and RG32_SINT. It also checks linear filtering for the
float formats and storage atomics for R32_UINT. This inventory covers the
FP32 reference. Revisit it for any precision or permutation change.

Run the [optional host CTest suite](fsr31-reference.md) with validation.
The host shim compiled 49 pipelines on Linux llvmpipe (Vulkan 1.3) and a
Windows RTX 3080 (Vulkan 1.4). Each ran the core path, the KHR path with
a 1.2 application and legacy controls with the feature, barrier, submission
or extension hidden separately. All readbacks matched. Tests also rejected
missing quad operations, R32_UINT atomics and the pipeline creation function.
These tests do not exercise the PS5 ICD. For each console configuration,
verify the driver build and link inputs, repeat the capability checks on
device and follow the [texture and presentation protocol](phase-0.md#early-console-probe).
Base and Pro remain unverified. Slim results cover only the synthetic tests above.
