# Proposal

## Why

The guarded Compact path has been tuned in a viewer. Other renderers need a way to reuse that path without taking a dependency on viewer code or the full upscaler.

## What Changes

- Publish an optional C99 Vulkan/RADV archive and headers for the paired 1080p to UHD path.
- Adopt that API in both Sponza and Hangar RT and verify the same profile against the 256 MiB budget and 60 FPS presentation target.

## Capabilities

### New Capabilities

- `fg-compact-sdk` provides independent Compact frame generation for renderers with their own GPU resources and presentation loop.

### Modified Capabilities

None.

## Impact

The optional GPU build, shaders, two PS5 applications, C consumer tests and integration documentation change. The default host library keeps its existing dependencies.
