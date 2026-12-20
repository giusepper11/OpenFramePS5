## Why
The UHD phase 2 traces show about 8 ms per pair in FG including optical flow. The viewers upload identical inputs twice and clear images overwritten by the first writer.

## What Changes
- Share uploaded motion and depth in the synchronous FSR + FG path.
- Skip redundant clears while preserving initialization of atomic, sparse and history data.
- Verify against phase 2 timings and matched reference frames.

## Capabilities
### New Capabilities
- `fg-work-reduction` covers efficient recording and matched validation.

## Impact
Private RADV recorder, both viewers and diagnostic scripts. No SDK ABI changes.
