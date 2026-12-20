# Frame generation evidence review

Reviewed 2026-12-16. This is a source review. No upstream code, weights,
binaries or captures were imported or benchmarked. Links pin the inspected
revisions where possible. Recheck each selected file and its dependencies
before distribution.

## How to use this review

The [roadmap](roadmap.md) prioritizes a native PS5 port of classic FSR 3.1.
Planned modes include bypass, temporal upscaling, Native AA, independent
Frame Generation with external real images and combined processing.
Use classic swapchain 3.1.7 for pacing guidance only. The v1 planner
selects resources and timestamps. Historical synthetic CPU and Vulkan
experiments provide no evidence of native playback. Compare techniques
by the resources they require, their behavior on missed deadlines and the
quality they preserve on the same inputs. Treat third-party timings and
host GPU results as leads for the [architecture study](ps5-architecture.md).
The production graphics API and shader toolchain remain open.

## What 30 rendered FPS changes

[AMD's FSR 3 guidance](https://gpuopen.com/fidelityfx-super-resolution-3/)
recommends at least 60 FPS **before** interpolation and strongly discourages
inputs below 30. The [swapchain manual](https://gpuopen.com/manuals/fsr_sdk/techniques/frame-interpolation-swap-chain/)
distinguishes 3.1.6 from ML generation 4.0.2. Applying the latter's threshold
to the classic sources would be misleading.

At constant screen speed, halving input frequency doubles displacement.
A feature moving at 960 pixels/s moves 32 pixels between 30 Hz inputs and
16 at 60 Hz. Repeated textures can match the wrong location, two surfaces
can occupy one block and neither endpoint may contain the newly visible
background. More search cannot recover missing evidence. Test motion range,
confidence rejection and visibility separately. A sharp but misplaced edge
may be worse in motion than a blurred one. [VFI perception research](https://www.ecva.net/papers/eccv_2022/papers_ECCV/html/1542_ECCV_2022_paper.php)
supports keeping visual review alongside objective metrics.

## AMD FidelityFX source audit

The latest published [SDK release v2.4.0](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/tag/v2.4.0)
at review time was dated 2026-10-28. The tag resolved to
[`7539ae8b6568ad29ed78a753404351daf3b5cca7`](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/7539ae8b6568ad29ed78a753404351daf3b5cca7).
The release includes multiple generations of effects. These are the candidates
verified against that tree.

| Component | What is available | Implication |
| --- | --- | --- |
| Classic frame interpolation | [3.1.6 header](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/include/ffx_frameinterpolation.h), C++ dispatch and [HLSL passes](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/internal/shaders) including `ffx_frameinterpolation_pass.hlsl` | The [integration API](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/docs/techniques/frame-interpolation-api.md) prepares depth and game motion with scale, jitter and camera conventions. The full path exceeds Level 1. |
| Optical flow | [Host code](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/internal/ffx_opticalflow.cpp) and [v5 compute shader](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/internal/shaders/ffx_opticalflow_compute_optical_flow_advanced_pass_v5.hlsl) with luma pyramid, scene detection, search, filter and scaling passes | Use with classic interpolation and game motion. The v5 filename identifies a kernel. The [older v1.1.4 header](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/c6efa6bf7f2027b3ec94f28578bb5965eabb9e55/sdk/include/FidelityFX/host/ffx_opticalflow.h) declares optical flow 1.1.2. The [new header](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/include/ffx_opticalflow.h) has no equivalent version macros. Pin by SDK commit. |
| Classic temporal upscaling | [3.1.6 header](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/upscalers/fsr3/include/ffx_fsr3upscaler.h) and [accumulation shader](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/upscalers/fsr3/internal/shaders/ffx_fsr3upscaler_accumulate_pass.hlsl) | Evaluate independently on native integration inputs. Keep resolution fixed when comparing interpolation. |
| Swapchain and ML | [Vulkan swapchain source](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/framegeneration/fsr3/vk/FrameInterpolationSwapchainVK.cpp) includes Win32 surface handling. The release also advertises swapchain 4.0.0, ML FG 4.0.2 and upscaling 4.1.2 with [signed DLLs](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/v2.4.0/Kits/FidelityFX/signedbin). | Vulkan support is explicit in this release. No matching portable ML implementation was identified in the tree. Driver-assisted pacing has separate PC hardware and driver requirements. Keep presentation local to the backend. |

The [classic technique](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/docs/techniques/frame-interpolation.md)
lists HLSL CS 6.2, CS 6.6 on some devices, typed UAV loads and
`R16G16B16A16_UNORM`. Check actual storage formats, wave assumptions,
descriptor layouts and barriers for the selected subset. Published DX12
memory figures exclude swapchain overhead and cannot size a PS5 allocation.

**License boundary.** The [top-level terms](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/docs/license.md)
and [kit terms](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/docs/license.md)
start with a binary redistribution default and enumerate exceptions under
MIT terms. The three classic host implementations and representative HLSL
files above are listed and carry permissive notices. Preserve copyright and
permission notices. Audit transitive includes, generated blobs and tools
individually. The [third-party list](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/3rdpartynotice.md)
includes vcpkg, DXC, graphics SDKs and sample dependencies. Pulling the
sample build into the portable core would expand both platform and licensing
scope.

## Color-only implementations worth comparing

| Reference | Method and likely cost drivers | Experiment and limitation |
| --- | --- | --- |
| [FFmpeg minterpolate](https://ffmpeg.org/ffmpeg-filters.html#minterpolate), [LGPL-2.1-or-later filter](https://github.com/FFmpeg/FFmpeg/blob/a969c0ca8ab42e99afa652baf1b724a241893a39/libavfilter/vf_minterpolate.c) | CPU block matching, bilateral or bidirectional estimation, overlapped compensation, cut detection. Search area and overlap drive work. | External offline comparator. Match timestamps, conversion range, boundary frames and lookahead. Record build options and licensing. |
| [ghostframe](https://github.com/Lyamon4/ghostframe/tree/2d04c0fddf1af00a2cd9810dc62c7ccdbbb150a9), MIT | Rust/WGSL, coarse-to-fine bilateral search on the midpoint grid, per-pixel choice among neighboring motions. | Compare against two directional fields on crossing objects. One vector per output block gives coverage but may select the wrong surface. |
| [afmf-linux](https://github.com/serialexperimentslainnnn/afmf-linux/tree/bc56e5bd0e3a6c328aedef664d0d36363fb58b36), MIT | Community Vulkan layer with [older FidelityFX flow](https://github.com/serialexperimentslainnnn/afmf-linux/blob/bc56e5bd0e3a6c328aedef664d0d36363fb58b36/shaders/fidelityfx/NOTICE.md), selectable flow resolution, static pixel checks and local fallback. | Test full versus half resolution on thin features. A stationary object may look like HUD. Layer integration is outside the SDK. |
| [RIFE](https://arxiv.org/abs/2011.06294) and [MIT ncnn Vulkan implementation](https://github.com/nihui/rife-ncnn-vulkan/tree/a7532fc3f9f8f008cd6eecd6f2ffe2a9698e0cf7), [FILM](https://github.com/google-research/frame-interpolation/tree/69f8708f08e62c2edf46a27616a4bfcf083e2076) (Apache-2.0 code) | Learned intermediate flow or multiscale feature synthesis. Include inference, activation memory, conversion and transport. | Optional offline large-motion comparators. Verify checkpoint rights separately. Inspect invented details and text. |
| [MAKO FG V1.33](https://github.com/eugeniosegala/MAKO/blob/c8e4b26cd1ca7b2f0702467d5a78d9d8e45aba85/engine/docs/mako-fg/MODEL_CARD.md) | Two-frame learned model with binary runtime and non-commercial terms. | Exclude from the redistributable baseline. Availability of a model download alone is insufficient. |

Compare on the same withheld images without motion-aligning predictions
to the answer. Record region errors, fallback rate, artifacts in playback,
memory and latency separately. Upstream scores differ in scenes, formats,
hardware and measurement boundaries. No ranking follows from those numbers.

## PS5 evidence and redistribution limits

[Swordpdf/ps5-framegen](https://github.com/Swordpdf/ps5-framegen/tree/64362101757cdd6f7df9eeb984cb53f03f1fbfca)
had no tag in the queried refs. Reviewed `main` at
`64362101757cdd6f7df9eeb984cb53f03f1fbfca`. Its
[shader notes](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/shaders/README.md)
trace to AMD [v2.3.0, 60f4ea81909200d8542eca14dccb2628b763a9a3](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/60f4ea81909200d8542eca14dccb2628b763a9a3).
Its backend observations concern that revision.

- The [C++ recorder](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/src/ps5_framegen.cpp)
  issues Vulkan compute work. A [separate pacer](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/src/ps5_framegen_pacing.h)
  handles clock ticks, resets and repeats. The [algorithm](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/docs/algorithm.md)
  estimates current-to-previous 8×8 block motion over seven pyramid levels,
  projects candidates to the midpoint and compares warped colors with a
  stationary candidate. It omits game vectors, the full disocclusion and
  inpainting paths, and separate UI. Test ambiguous textures and moving HUD.
- The project reports Vulkan 1.1, extended storage image formats and compute
  subgroup quad operations, with driver-specific binding constraints.
  [CI](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/docs/testing.md)
  checks synthetic region errors on lavapipe, pacing and shader rebuilds.
  Console timings and aligned game-frame comparisons are author reports.
- Its [license table](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/README.md#licences)
  assigns GPL-3.0-or-later to host code, tests, docs and most tools, with
  exceptions for [MIT shaders](https://github.com/Swordpdf/ps5-framegen/blob/64362101757cdd6f7df9eeb984cb53f03f1fbfca/shaders/LICENSE.txt),
  their generated include and separately licensed stb. Study the host design
  independently. Do not copy GPL code into the MIT library.

[Sony describes developer access](https://sonyinteractive.com/en/news/blog/showing-your-game-to-playstation/)
after approval and agreement. Keep restricted materials out of public builds.
The community [PS5_Vulkan tree](https://github.com/mihawk-99/PS5_Vulkan/tree/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc)
documents a Mesa RADV port and ps5vk, with on-device system module
dependencies, [open conformance gaps](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/docs/CTS_GAPS.md)
and compute/transfer work sharing the graphics ring. Its
[notices](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/NOTICE.md)
identify GPL-3.0-or-later platform code and separate compiler dependencies.
Review the exact toolchain, headers, runtime and linking terms before any
distribution. An optional adapter alone does not settle those obligations.

**Decision.** Use the [standalone RADV probe](ps5-radv.md) for the first
authorized experiment. General
retail availability, conformance, asynchronous overlap and compatibility on
Base, Slim and Pro are unresolved. Advance each target only through the
[hardware checks](phase-0.md#early-console-probe).

See the [classic source inventory](fsr31-inputs.md) for per-file hashes and exclusions.
