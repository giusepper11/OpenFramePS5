# Design

## Context

The installed OpenFrame::openframe target builds src/plan.c. The v1 frame has one extent, time and three opaque handles. Its lifetime ends after planning. It cannot describe asynchronous resources, motion units or two resolutions. The existing CPU and Vulkan experiments measure custom algorithms. Their comparison budgets do not estimate FidelityFX costs.

## Goals / Non-Goals

Deliver both classic AMD effects through one adapter interface. Keep a working real-frame path throughout integration. Target independent game adapters with control over the renderer. Exclude game discovery, per-title patches in the library, ML effects and a new color-only algorithm. Retain historical research and tests.

## Decisions

### Pin the upstream implementation

The public tag omits generated permutation headers and git_hash_branch.h. Use an explicit host permutation inventory and compile the audited HLSL directly to SPIR-V with DXC. Record source revision, compiler identity, flags, defines, reflected layouts and output hashes. Verify two independent builds and reject incompatible inputs. Keep generated files in the build tree.

Use an optional offscreen Vulkan backend to load verified modules, check device requirements, bind resources and constants, synchronize dispatches and read back intermediate images. Compare synthetic sequences by pass, extent, reset state and real frame IDs. Keep the comparison policy fixed before measuring candidates. Host results cannot qualify PS5 playback.

Start with [AMD SDK v2.4.0](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/tag/v2.4.0), commit `7539ae8b6568ad29ed78a753404351daf3b5cca7` from the existing source audit. Verify the tag, headers and latest public classic 3.1 revisions before import. Record any newer candidate for explicit review. Floating dependencies would make image comparisons irreproducible.

Track upscaler and interpolation 3.1.6, the matching optical flow sources and shared headers by path, hash, origin, modifications and notice. Review transitive includes, generators, binaries and redistribution terms separately. Package only cleared inputs. Provide local acquisition instructions for necessary user-supplied dependencies. Keep upstream sources separate from portability edits and compare against the unmodified revision after updates.

### Separate the installed contract from execution

Keep v1 intact. Add a public C99 header with independent size and version fields, opaque per-view contexts, typed status and capability queries. Export an optional native target. Keep platform types, AMD host implementation dependencies and translation details private. Reusing of_frame would change its layout and conflate planning with submission. Host validation can use a recording test backend that never advertises native playback.

The adapter supplies device and queue access, borrowed resource views with format, transfer, usage and state, render and display extents, view and frame IDs, source time and delta, jitter in render pixels, vector direction and scale, depth convention, camera data, exposure policy, optional masks, reset and readiness. Document conversions to the pinned dispatch conventions once. Reject ambiguous mappings. The SDK owns internal textures, history, pipelines, barriers, completion tracking and scheduling. The adapter owns game images, HUD content and the final platform presentation connection.

| Mode | Scene source | Result |
| --- | --- | --- |
| Bypass | Original game path | No SDK work |
| Upscale | Jittered render color and temporal inputs | Display-size real image |
| Native AA | Same-size jittered input and temporal inputs | Filtered real image |
| FG only | External display-size real image and matching render depth, motion and metadata | One eligible intermediate |
| Combined | Upscale inputs with FG preparation for the same real frame | Reconstructed real images and eligible intermediates |

Use a documented no-UI or separate-overlay path for FG. Expose unsupported composition explicitly. Prepare each real frame once. Track accepted, submitted, completed and presented states separately. Reset per-view history on discontinuities. Never mix a real sequence with interpolated images. Validate before mutation. On partial failure retain fences for outstanding uses, invalidate affected history and preserve the adapter's original presentation option.

### Prove native feasibility early

Build the pinned RADV archive and link a separate diagnostic application before console testing. Verify source revisions, archive provenance, entry point and platform imports. Keep the executable and third-party runtime local. Link success establishes build readiness only. Record device and presentation results separately.

Stage the diagnostic as a local homebrew folder for ShadowMount Plus with a distinct test identity, executable, metadata and reproducibly built runtime companion. Check the container against the linked ELF. Treat PS5 Slim on firmware 13.60 as a test target until device logs establish the result. Keep this folder outside the SDK installation.

Target Vulkan 1.4 in the PS5 RADV application. Preserve Vulkan 1.2 as the minimum for the existing shader inventory. Check the physical device version separately from the application target. Query and enable Synchronization2 before use, resolving core commands on Vulkan 1.3+ or KHR commands through the advertised extension on 1.2. Use equivalent legacy barriers and submission if the feature or either command is unavailable. Record the actual path and compare a known compute readback across paths. A host loader shim can exercise selection and fallback without qualifying the PS5 driver.

Start with a native texture read, compute write, barrier, completion and readback on a named PS5 configuration. Verify shader compilation, binding conventions, subgroup operations, precision, typed storage formats, timestamps and presentation access against the actual backend. Record missing features and stop dependent work when no equivalent is available. A desktop Vulkan pass cannot certify these operations on console.

Port the upscaler first, then optical flow, preparation and interpolation. Validate intermediate buffers against the pinned AMD host reference on the same synthetic sequences. Freeze precision-specific error thresholds and comparison masks before collecting candidate results. Require exact dimensions, frame identities, ordering and reset behavior. Document deviations and fail comparisons outside the recorded tolerances.

Use AMD swapchain 3.1.7 as a behavioral reference. Its desktop presentation interfaces do not define PS5 submission. Begin with ordered work and bounded in-flight slots. Reserve the real presentation when a generated slot cannot be met. Hold borrowed views through their last GPU and display use. Drain before destruction. Add concurrency only after measuring queue contention.

## Risks / Trade-offs

- Missing engine data → report the missing prerequisite and keep bypass available. A v1 candidate says nothing about FG readiness.
- Toolchain or distribution gaps → isolate dependencies, document the blocked capability and keep the portable package independently buildable.
- Low input rate and limited headroom → compare real-only and enabled runs under load. Treat 30→60 as an experiment given [AMD's input-rate guidance](https://gpuopen.com/fidelityfx-super-resolution-3/). Test 60→120 only on suitable displays.
- Incorrect vectors, cuts or UI → replay known camera motion, disocclusions, thin geometry, overlays and resets before qualifying a game build.

## Migration Plan

Update README, roadmap and architecture first. Preserve the research record and remove custom pruning from the release prerequisites. Deliver contract tests and a template before enabling native modes. Qualify each effect independently, then combined operation in one game adapter. Publish measured results per configuration. Disable a failing mode, drain outstanding uses and return to game presentation. Removing the optional backend leaves the original planner and consumers usable.
