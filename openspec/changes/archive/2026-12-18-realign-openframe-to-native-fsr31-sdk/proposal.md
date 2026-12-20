# Proposal

## Why

PS5 modders need a reusable port of AMD's classic FSR 3.1 upscaler and Frame Generation. The current roadmap prioritizes custom color-only interpolation, while the installed planner can only select resources and timestamps.

## What Changes

- Target the experimental PS5 RADV backend at Vulkan 1.4, retain Vulkan 1.2 shaders and use Synchronization2 when available.

- Generate reproducible HLSL permutations and run a separate Vulkan host reference for the pinned classic effects. Keep reference tools and outputs outside the installed SDK.

- Make native PS5 execution of both AMD effects the release goal. Keep the existing planner, synthetic experiments and Vulkan checks available as references. Stop treating custom motion search milestones as prerequisites.
- Pin and audit FidelityFX SDK v2.4.0 as the initial source for classic upscaling and Frame Generation 3.1.6, including optical flow. Use swapchain 3.1.7 as a presentation reference.
- Provide one versioned C interface for independent game adapters. Allow upscaling, Native AA, Frame Generation with an external real image, combined operation and bypass.
- Put shader dispatch, internal storage, history, synchronization and pacing in the SDK. Let adapters supply game resources, their meaning, UI integration and presentation access.
- Ship a documented adapter template and publish support by tested game build, console configuration and mode. Distinguish host validation, native execution and measured presentation.

## Capabilities

### New Capabilities

- `fsr31-integration` covers adapter inputs, actual AMD effects, resource lifetime, presentation and failure behavior on PS5.

### Modified Capabilities

None. The v1 planner retains its current color-only and richer path semantics.

## Impact

Update project direction, integration documentation, CMake packaging, public headers, examples and tests. Add an optional native backend with reviewed upstream dependencies. Preserve the standalone C99 target and existing C++ consumers. Native release requires a usable console toolchain and hardware evidence. No universal game compatibility or fixed output rate is assumed.
