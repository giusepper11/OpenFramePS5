# Proposal

## Why

The host suite checks motion and pixel arithmetic at small synthetic extents.
Choosing a PS5 pipeline requires a reproducible comparison of how search work,
storage and dependencies grow before investing in full Hybrid synthesis.

## What Changes

- Define a test-only resource model for full-resolution, reduced-resolution
  and hierarchical motion with full-resolution output.
- Document pass dependencies, provisional budgets, quality controls and
  experiments for wave size, LDS, registers and precision.
- Record a recommendation for the pending Vulkan work and a separate plan
  for measuring concurrent rendering on PS5.

## Capabilities

### New Capabilities

- `gpu-workload-estimation`: Compare synthetic workload and memory estimates
  across candidate pipelines without requiring a GPU.

### Modified Capabilities

None.

## Impact

Extend the host laboratory and architecture notes. Keep the SDK, existing
protocol outputs and Vulkan tests unchanged. No production shader, console
integration or implementation of `add-vulkan-hybrid-synthesis` is included.
