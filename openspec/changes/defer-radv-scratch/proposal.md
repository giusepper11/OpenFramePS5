# Proposal

## Why
The UHD viewer baseline keeps readback and optional correction resources allocated while idle. Two full-resolution FP32 intermediates also have disjoint lifetimes.

## What Changes
Allocate optional resources only when needed, share one sequential scratch image and compare measured allocations and frame content against the baseline.

## Capabilities
### New Capabilities
- `radv-scratch-lifetime` governs optional resources and sequential image reuse.

### Modified Capabilities
None.

## Impact
Private RADV temporal code, shared effects adapter, local test viewers and offline analysis. No ABI or shader changes.
