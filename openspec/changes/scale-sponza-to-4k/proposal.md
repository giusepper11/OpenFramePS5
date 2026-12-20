# Proposal

## Why
Measure whether the PS5 can reconstruct 1080p to UHD and present interpolated frames at 60 Hz with the same scene and camera path.

## What Changes
Build 8 quadruples input and output pixels, saves six matched sets and records elapsed times and confirmed presentations.

## Capabilities
### New Capabilities
- `sponza-uhd` covers the UHD comparison and hardware measurements.

### Modified Capabilities
None in the archived specifications.

## Impact
Sponza, RADV extent checks, host tests and console resources change. The public C interface stays stable.
