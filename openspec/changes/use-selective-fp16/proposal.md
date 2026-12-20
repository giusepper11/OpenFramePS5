# Proposal

## Why
UHD display color intermediates dominate GPU allocation size. Lower storage precision could reduce both allocation size and memory traffic.

## What Changes
- Add opt-in half-float color storage to the RADV viewers while retaining FP32 shader arithmetic and FSR histories.
- Compare quality, allocations, referenced bytes and timing against the phase 1 UHD workloads.

## Capabilities
### New Capabilities
- `radv-selective-precision` covers the mixed storage viewer path and matched comparisons.

### Modified Capabilities
None.

## Impact
Private RADV backend, generated local shader variants and test viewers. Keep the original shader inventory and public ABI intact.
