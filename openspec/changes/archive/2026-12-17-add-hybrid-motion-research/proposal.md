# Proposal

## Why

Protocol 4 loses valid border samples and blends moving textures during
brightness changes. Its one-sided choices also carry errors through crossings.

## What Changes

- Compare a seventh, hybrid CPU method against the six controls on the
  same 47 pairs. Keep protocols 1–4 and the default unchanged.
- Combine global and local confidence, compensate exposure, reconstruct
  valid borders and recheck ambiguous one-sided visibility.
- Test motion history separately on a sequence with a disappearing cue.
  Report source choices alongside confidence, errors and recovery counts.
- Specify the passes and parity checks for an experimental Vulkan compute backend.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` adds protocol 5, a bounded motion prior
  from real inputs and per-pixel diagnostics.

## Impact

Only the host lab, its tests and documentation change. The installed C99
SDK stays independent of Vulkan. Device execution remains future work.
