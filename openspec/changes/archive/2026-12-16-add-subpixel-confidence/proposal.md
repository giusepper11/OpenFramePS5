# Proposal

## Why

The adaptive reference nearly solves the original integer translations.
It still depends on exact RGB matches, so those results tell us little
about fractional motion, ambiguous textures or changing appearance.

## What Changes

- Compare a sixth CPU predictor with the five controls. Estimate motion
  confidence and use half-pixel bilinear reconstruction on supported holes.
- Add eight synthetic stress scenes and paired error, decision and
  confidence maps in protocol 4. Report the original and extended sets
  separately, including regressions.
- Preserve protocols 1 through 3, including the default.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` gains deterministic fractional sampling,
  confidence diagnostics and robustness comparisons.

## Impact

Only the private C99 quality lab, tests and documentation change. No new
runtime dependency or public API. This comparison precedes GPU work.
