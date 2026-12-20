# Proposal

## Why

The console capture shows soft surface detail and an incomplete HUD label. Players need to isolate filtering, reconstruction and sharpening from camera movement while retaining the existing HD playback target.

## What Changes

- Preserve higher resolution material maps with mip filtering and anisotropy.
- Add adjustable RCAS, a camera lock and two 1080p reference views.
- Refine temporal inputs and show comparison state alongside the two FPS measurements.

## Capabilities

### New Capabilities

- `sponza-image-quality` covers surface detail, temporal inputs, sharpening and matched camera comparisons.

### Modified Capabilities

None.

## Impact

Extends the pending Sponza changes in the optional viewer, private Vulkan code and local package. Preserve the 960×540 to 1920×1080 default and original C99 API.
