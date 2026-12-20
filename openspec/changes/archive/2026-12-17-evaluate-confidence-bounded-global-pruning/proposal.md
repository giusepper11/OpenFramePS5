# Proposal

## Why

Extrema-first progressive scoring matched full recovery on 138 synthetic pairs but exceeded the comparison target on three rejected 127×73 parallax pairs. The first completed shift retained the observed lead on every pair, leaving late winners poorly tested.

## What Changes

- Compare the existing extrema-first search with a variant that limits pruning thresholds using the highest acceptable full cost. Keep exhaustive compensated global scoring as the independent quality reference.
- Test the same 138 pairs and separate adversarial controls for pilot misranking, close competitors and positive ties. Verify reliability, every accepted estimate, every pixel route and RGB.
- Report savings and regressions against the existing order, including the three overruns, search depth and opportunities to resolve ambiguity earlier. Keep cost overruns visible even when quality matches.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` adds an opt-in paired host comparison of confidence-bounded pruning and its failure cases.

## Impact

The scaled quality lab, C tests, CTest and research documentation change. The existing workload estimator already accepts observed progressive traces. Its formulas and CLI stay fixed, as do earlier comparisons, Half Search local motion, the installed SDK and GPU code.
