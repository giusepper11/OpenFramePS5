# Design

## Context

The paired Compact path in src/radv/effects_impl.inc submits its own commands, waits for queue completion and writes tiled display memory. External renderers already own these operations.

## Goals / Non-Goals

**Goals** Reuse the existing interpolation work with explicit GPU resource lifetimes. Keep the portable CPU package and paired viewer API stable.

**Non-Goals** Frame interception, game modifications and third-party runtime certification.

## Decisions

- Add a Vulkan recording interface alongside the synchronous one. A change to the existing dispatch semantics would invalidate callers that consume completed display slots immediately.
- Start with native processing-size output. Let callers choose scaling, UI composition and presentation. This avoids requiring UHD display allocations in texture-only applications.
- Give the host control of submission and completion. Document when history can be reused and how to recover from abandoned work. Shared temporal resources make unconstrained overlapping jobs unsafe.
- Separate the memory budget from actual measured consumption. A portable byte estimate cannot capture driver-specific overhead.
- Test an independent C consumer with synthetic images and document public compatibility evidence separately. A shared graphics API alone cannot establish resource or synchronization compatibility.

## Risks / Trade-offs

- Stale history after cuts → test resets after a valid pair.
- Borrowed images reused too soon → document barriers, queue ownership and completion before reuse.
- Packaging drift → compile against installed headers and verify the PS5 archive separately from host execution.

## Migration Plan

Ship the new interface as an optional path. Existing clients keep using Compact paired presentation. Roll back an integration by retiring pending GPU work and returning to the previous presentation path.
