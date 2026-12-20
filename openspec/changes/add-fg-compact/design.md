# Design

## Context
The shared viewer backend builds generation and temporal contexts together. The existing allocation gate can reject excessive requests and the existing profiler tracks owned Vulkan bytes and per-pass time.

## Goals / Non-Goals
Keep generation usable independently, fit a 256 MiB owned effects budget and target 30 real frames plus 30 midpoints per second. Preserve the existing combined profile. Native UHD interpolation, retail game compatibility and a cap on total console memory are outside scope.

## Decisions
- Use an opt-in profile with 1080p real endpoints and matching motion, depth, optical flow and interpolation grids. Avoid allocating temporal history and avoid temporal jitter in the standalone path.
- Expand each endpoint and midpoint during GPU presentation to avoid persistent UHD effect images. Keep the display layout and HUD in output coordinates.
- Retain the allocation gate for the full lifetime. Keep borrowed, imported and driver resources distinct. Record any diagnostic capture overhead and disclose which path was measured.
- Compare section-level rates and memory with the earlier full profile. Compare matched real and midpoint output independently, including visible detail loss. Identify synthetic tests and actual PS5 runs separately.

## Risks / Trade-offs
Spatial scaling may soften textures and introduce temporal shimmer. Flow resolution can affect occlusions. A mean displayed rate near 60 does not establish uniform pacing. Limit failures, absent captures and missing timings must remain visible. Keep verified rollback images and run one title at a time.
