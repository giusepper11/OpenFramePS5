## Why

Build 11 loses rear motion through glass and spends about five milliseconds per frame pair tiling CPU readbacks. Other adapters need reusable processing.

## What Changes

- Accept reactive and transparency masks and separate foreground and background motion.
- Write registered UHD VideoOut buffers from the GPU when supported.
- Exercise all three paths in Sponza with matched captures and confirmed timings.

## Capabilities

### New Capabilities
- `radv-layered-presentation` provides experimental RADV inputs, layered processing and direct scanout.

### Modified Capabilities

## Impact

Private Vulkan backend, Sponza adapter and tests. No new dependency on a game in the portable library.
