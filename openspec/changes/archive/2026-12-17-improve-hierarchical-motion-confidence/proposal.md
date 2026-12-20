# Proposal

## Why

On synthetic subpixel and transparency target 1, hierarchical refinement
adds 35,620 absolute error units per frame over half search at the lower
corners. At occluder target 3 the B-only strip worsens from 5,192 to
8,826 despite lower whole-frame error.

## What Changes

- Evaluate a separate hierarchical confidence policy that checks how many
  pixels support a refined match near borders and retains trustworthy
  coarse evidence when refinement agrees on motion at a mixed boundary.
- Compare the candidate against half search and the original hierarchical
  result on the same pairs. Include diagnostics, lossless panels and
  isolated controls for each correction.
- Require the known failures to improve and review protected regions
  individually before recommending larger tests.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` gains a controlled comparison of hierarchical
  confidence policies with explicit border and occlusion acceptance checks.

## Impact

Scope is limited to the CPU laboratory under `tests/quality`, its CTest
coverage, comparison reports and roadmap. Preserve the original comparison,
numbered protocols, workload estimator and installed SDK. The pending
Vulkan synthesis change and all shaders remain untouched.
