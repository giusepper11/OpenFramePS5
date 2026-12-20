# Proposal

## Why
Aggregate frame timing hides which OpenFrame passes use most GPU time and which allocations could be shared on PS5.

## What Changes
- Instrument the private RADV backend with opt-in timestamp queries and unique resource accounting per pass.
- Run controlled 1080p to UHD FSR 3.1.6 and FG workloads on Sponza and Hangar RT.
- Validate reports independently and summarize timing and memory in common units.

## Capabilities
### New Capabilities
- `radv-pass-profiling` covers optional pass telemetry and reproducible viewer reports.

### Modified Capabilities
None.

## Impact
Private RADV code, viewer diagnostic builds and test scripts. No public C99 API or new runtime dependency.
