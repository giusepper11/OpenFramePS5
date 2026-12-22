# OpenFrame AGC SDK preview · ABI 1

This optional C99 component is GPL-3.0-or-later. See COPYING in the
local package or games/present/native_graph/COPYING in the source tree.
The separate MIT OpenFrame library has its own CMake installation.

## Build a local package

From the repository root, prepare the pinned PS5_Vulkan toolchain and
platform headers as described in games/present/viewers.md. Use its
Prospero Clang 18 wrapper, llvm-ar, llvm-nm, Python 3.12+, Bash, Git,
spirv-val and a prepared private LSFG 4.0 kit as in docs/lsfg-integration.md.
The kit needs its bin, lib, data, tools, work/glsl and work/ngs directories.
Set OF_NGP_KIT to that directory. Set FGNG_SOURCE to the unmodified
Swordpdf/ps5-fgng checkout at 818e3108fc49ed38324f4fdb3623a7db08ff30a0.
Use PS5_VULKAN at 7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc with platform SDK
b83202be73e930050e00de0f1b4d9ec46c0391bf. Choose a fresh output directory.

```sh
export OF_NGP_KIT FGNG_SOURCE
bash sdk/build.sh "$PS5_VULKAN" build/openframe-agc
(cd build/openframe-agc && sha256sum -c SHA256SUMS)
```

The local archive embeds private shader data. Keep it and linked applications
local. The source release excludes generated packs, archives, tools, assets
and console images. No scene assets or Vulkan driver are needed to compile
this SDK. In the complete repository use cmake -P cmake/check.cmake. For a source
preview ZIP run the synthetic tests directly from its root.

```sh
cc -std=c99 -DLAB_SDK72 -Isdk/include -Igames/present/native_graph \
  sdk/agc.c sdk/example.c sdk/test_agc.c -o contract
./contract
```

## Use the SDK

Include <openframe/agc.h> and link lib/libopenframe_agc.a before the platform
AGC, AGC driver, kernel and C runtime libraries. See example.c. The caller
initializes AGC once, owns presentation and serializes all calls. The SDK
supports one active stream, LSFG 4.0 Flow 33 X2, midpoint phase 0.5.

1. Initialize OF_AGC_ABI with a byte budget. The measured runtime needs
   38 MiB. Leave both callbacks null for direct memory or provide both.
   Custom allocations must be fresh, disjoint, CPU writable, GPU visible,
   2 MiB aligned, and valid for the entire requested span. Honor the high
   32 address bits of the fixed allocation hint. Keep callback state alive
   until shutdown. Do not reenter the SDK from callbacks.
2. Register disjoint, 64 KiB aligned, single-sample, single-level 3840×2160
   surfaces in slots 0, 1 and 2. Supply byte capacities, never end addresses.
   Inputs use BT.2020 primaries and 80 cd/m² per linear unit. Both must have
   the same format. Output is full-range PQ A2R10G10B10.

   | Slot | Layout | Pitch bytes | Minimum bytes |
   | --- | --- | ---: | ---: |
   | 0, 1 | OF_AGC_LINEAR_FP16 | 30720 | 66355200 |
   | 0, 1 | OF_AGC_RX_FP16 | 0 | 66846720 |
   | 2 | OF_AGC_RX_PQ10 | 0 | 33423360 |

   RX is uncompressed 64 KiB R_X with no additional swizzle or metadata.
   The caller must verify the physical layout. Vulkan optimal tiling alone
   cannot establish compatibility. The SDK cannot infer it from an address.
3. Wait for producer visibility before marking a frame ready. Submit the
   older slot followed by the other slot with consecutive sequence IDs.
   Wait for display retirement before generating. Only OF_AGC_OK from
   of_agc_generate_frame permits displaying the output. The call waits
   for GPU completion. Reuse only the older input and submit one new frame
   per subsequent pair. Presenting real frames remains the caller's job.
4. Use of_agc_enable(0) to clear history and disable generation. Reset with
   of_agc_enable(1) before changing surfaces or restarting a sequence.
   Registration is frozen while history exists. Unsupported sizes and SDR
   return OF_AGC_BYPASS. Handle bypass by presenting real frames, restoring
   supported registrations if needed and starting with two fresh frames.
   Do not treat an invalid descriptor as a usable surface.
5. Read of_agc_get_stats before shutdown. Counters cover successful pairs,
   history seeds and three runtime allocations. They exclude caller surfaces,
   the renderer and display. After OF_AGC_FAILED stop and shut down before
   reopening. After OF_AGC_IN_FLIGHT keep all mappings until process teardown.
   Never reuse an outstanding surface. Normal shutdown releases SDK storage
   while leaving registered surfaces under application ownership.

The presenter can overlap a fenced producer with display confirmation.
The SDK itself submits synchronously. See games/present/surface70-72.md
for the test applications, measured scopes and limits.
