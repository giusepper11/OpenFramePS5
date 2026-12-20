## Context
Hangar is an animated glTF scene in AMD's local media tree.

## Goals / Non-Goals
Compare raster, shadows, reflections and both at identical times. Preserve the existing Sponza title. Avoid bundling third-party media in source control.

## Decisions
Share VideoOut, temporal inputs and FSR integration. Use rigid motion batches with previous transforms. Require Vulkan ray query features before building acceleration structures. Record confirmed flips separately from captures.

## Risks / Trade-offs
RT cost and driver support require hardware checks. Opaque geometry and single bounce shading approximate the original materials. Keep 1440p optional until 1080p has a measured baseline.
