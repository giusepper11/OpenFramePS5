# Proposal

## Why

On each of the three synthetic HUD targets, global motion changed 28 of 44
reticle pixels and 48 of 112 neighboring pixels. Phase 2 needs to test
whether local motion can protect stationary detail and follow multiple
surfaces without losing the exact translation controls.

## What Changes

- Add an opt-in protocol 2 to the host laboratory. Keep the default
  protocol 1 CSV and images unchanged.
- Compare a private, deterministic C99 local midpoint predictor with
  repeat, blend and global motion on identical input pairs.
- Exercise opposing motion and an opaque moving foreground. Measure
  errors on the reticle, its surroundings and partially visible surfaces.
- Expose which pixels use stationary, matched, single-source or fallback
  samples. Include all of them in the quality scores.
- Require exact HUD and translation controls, and report remaining
  border, occlusion and fallback errors before any GPU work.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` — extend the existing laboratory with a
  versioned local-motion comparison, regional checks and decision maps.

## Impact

Limit changes to the private laboratory, its CTest registration and
documentation. Retain the existing planner, marked-cut behavior, installed
C ABI and dependency set. This experiment uses synthetic RGB8 images on the
host. GPU dispatch, game integration and PS5 qualification remain separate.
