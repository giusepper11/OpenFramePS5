# Proposal

## Why
The combined temporal upscaler and frame generator exceeded 256 MiB during construction in both PS5 viewers. A standalone profile can operate on existing real frames and reserve UHD expansion for presentation.

## What Changes
- Add opt-in FG Compact to Sponza and Hangar RT with independent 1080p interpolation and optimized optical flow.
- Present both frame types spatially at 3840×2160 with a 60 Hz target.
- Enforce a 256 MiB cap on tracked owned effect allocations, including playback, and evaluate quality against matched references.

## Capabilities

### New Capabilities
- `fg-compact` covers standalone generation, bounded allocation and UHD presentation.

### Modified Capabilities
None.

## Impact
The changes affect the private RADV backend, both sample viewers, shader build and diagnostic checks. Preserve the default path and installed SDK ABI. No retail game integration is involved.
