# Proposal

## Why
Hangar RT build 8 recovered contrast but showed greater frame variation and midpoint excursions near the shadow on the floor. Build 9 should stabilize those regions while retaining sharp detail.

## What Changes
- Add an opt-in presentation correction using the real frames on either side of a midpoint.
- Measure temporal variation, sharpness, GPU cost and owned memory on matched UHD runs.

## Capabilities

### New Capabilities
- `fg-compact-midpoints` covers endpoint-guided stabilization during Compact presentation.

### Modified Capabilities
None.

## Impact
The shared RADV viewer path, diagnostic builds and Hangar captures change. The public SDK, HUD and existing profiles remain unchanged.
