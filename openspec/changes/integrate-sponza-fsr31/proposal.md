# Proposal

## Why

The first Sponza viewer establishes raster playback. Players need repeatable comparisons of reconstruction and interpolation from the same scene on console.

## What Changes

Add independent DualSense switches, a comparison HUD and Vulkan image inputs for the pinned FSR 3.1.6 shaders. Preserve the original synthetic profile.

## Capabilities

### New Capabilities

- `sponza-comparison` covers switching, history and measured real and presented frame rates.

### Modified Capabilities

None.

## Impact

Depends on add-sponza-homebrew. Extends private RADV paths and local packaging. Leaves the public C99 ABI unchanged.
