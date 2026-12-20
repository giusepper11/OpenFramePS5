# Proposal

## Why

Confidence inheritance recovered the B-only strip but background error increased in 24 of 48 scaled synthetic parallax cases. The existing layer totals and worst crops leave open how much damage comes from blocks spanning both layers.

## What Changes

- Add an opt-in CPU report that partitions parallax results by block composition and compares corrected predictions with the matched veto-only control.
- Trace changes in sampling decisions and RGB error back to block evidence and the existing paired crops. Account for gains, losses and unchanged outcomes per target.
- Keep half search as the baseline, full-size global scoring fixed and the original 64×48 regression reproducible.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` gains a repeatable breakdown of inheritance effects by block composition and layer.

## Impact

The work affects the synthetic host lab under `tests/quality`, its CTest coverage and experiment documentation. The installed SDK, motion policy and Vulkan runner stay unchanged. Coarse global scoring remains a separate experiment.
