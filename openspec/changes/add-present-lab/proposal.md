## Why

Measure presentation cadence independently of the interpolation algorithm.

## What Changes

Add a standalone synthetic PS5 title, host tests and a packaging profile.
Share the viewer's tiled pixel addressing and small HUD font.

## Capabilities

### New Capabilities

- `present-lab` exercises tagged flips on title-owned SDR buffers.

## Impact

The diagnostic uses the existing PS5 toolchain. No installed SDK interfaces change.
