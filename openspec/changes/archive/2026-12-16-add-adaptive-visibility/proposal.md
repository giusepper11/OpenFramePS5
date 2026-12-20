# Proposal

## Why

Occlusion accounts for 384 of 408 wrong pixels in the Phase 2 synthetic
run. Repeating A also loses newly revealed texture that only B contains.

## What Changes

- Add a private adaptive CPU predictor that revisits unsupported pixels
  using motion support and endpoint visibility.
- Compare it with all four existing methods in opt-in protocol 3 on
  exactly the same targets. Retain both earlier protocols.
- Export both decision maps and measure each visibility strip separately.
  Exercise reversed motion, ambiguity and unrelated controls.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` gains adaptive selection, compatibility
  checks and auditable paired output.

## Impact

Changes are confined to the host quality lab, its tests and documentation.
The installed SDK, planner and dependencies stay unchanged. Synthetic
results do not establish real-time performance or console quality.
