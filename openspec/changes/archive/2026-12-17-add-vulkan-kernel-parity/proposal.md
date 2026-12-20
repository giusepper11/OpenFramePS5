# Proposal

## Why

Protocol 5 established Hybrid as the CPU quality reference on synthetic
64×48 images. Copy, blend and half-pixel reconstruction provide a small
first Vulkan experiment with exact CPU expectations for shader arithmetic,
dispatch boundaries and readback.

## What Changes

- Add an opt-in offscreen Vulkan parity test that compares copy, equal RGB8
  blending and half-pixel reconstruction with CPU expectations.
- Cover the 50 eligible synthetic protocol 5 pairs and a padded 127×73
  control that crosses workgroup boundaries on both axes.
- Report the Vulkan device, the test inputs and any mismatch. Establish
  parity on a software Vulkan device with validation enabled before adding
  motion estimation and Hybrid synthesis.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` adds an opt-in offscreen device parity test for
  the first three Vulkan compute kernels.

## Impact

The host tests and development instructions gain an optional Vulkan loader,
headers, shader compiler and compute implementation. The installed C99 SDK
and the existing CPU protocols retain their build and runtime requirements.
Physical GPU execution, sustained playback and PS5 compatibility require
separate measurements.
