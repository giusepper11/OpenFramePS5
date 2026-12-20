# Design

## Context

The viewers share a fixed resolution path with paired presentation. Sponza and Hangar RT use different scene parameters and own their presentation resources.

## Goals / Non-Goals

**Goals** Keep the guarded shader path and budget comparable across two clients and an independent C consumer.

**Non-Goals** Arbitrary scaling ratios, a replacement for the full FSR path, and integration into retail games.

## Decisions

- Use an optional static archive with public C99 headers. Linking this target isolates Vulkan dependencies from the default CPU build and avoids compiling a copy of the implementation in each viewer.
- Let renderers supply GPU resources, scene depth parameters and optional layers. Borrowing them avoids extra full-frame copies. The renderer retains responsibility for synchronization and slot reuse.
- Keep history, pair selection and effect accounting in the shared implementation so adapters cannot drift in their handling of reset frames or the memory cap.

## Risks / Trade-offs

- A stale midpoint after a scene cut could corrupt presentation. Exercise first frame and reset separately from steady state.
- A host link test cannot measure console throughput. Record per-section PS5 display rates, GPU timings and tracked memory against the previous results.

## Migration Plan

Build the independent consumer first, then link both viewers against the archive. Keep prior images available for rollback and test one title at a time.
