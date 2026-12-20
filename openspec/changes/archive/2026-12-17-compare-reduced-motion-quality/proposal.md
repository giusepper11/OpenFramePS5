# Proposal

## Why

At 1080p the synthetic model charges 291,600 extra block candidates and
775,680 additional peak bytes for hierarchical refinement over half search.
We need paired visual evidence to decide whether the extra work recovers
odd shifts and fine detail without damaging overlays or occlusion edges.

## What Changes

- Compare half-resolution motion with the same coarse estimates refined
  over a full-resolution 3×3 neighborhood. Include full search as a control.
- Reconstruct all three at the original output size on the same withheld
  synthetic midpoints. Keep reconstruction and fallback rules fixed.
- Export lossless side-by-side images and absolute errors. Report matched
  regional scores and the worst regressions alongside any gains.
- Document whether to keep half search, pursue refinement or investigate
  a failure before scaling up.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` gains an independent host comparison of motion
  search scales with deterministic visual and numerical evidence.

## Impact

Add an opt-in comparison runner and C tests under `tests/quality` and record
results in the lab documentation and roadmap. Preserve protocols 1–5,
workload estimates, the public SDK and all Vulkan artifacts. Console
measurements and `add-vulkan-hybrid-synthesis` remain separate.
