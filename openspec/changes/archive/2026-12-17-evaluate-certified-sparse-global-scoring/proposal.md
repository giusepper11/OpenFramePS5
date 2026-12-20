# Proposal

## Why

Reduced global scoring missed reliable recovery in six of sixteen stress cases per extent. Full scoring represents odd motion but exceeds the provisional comparison budget, so test whether a subset of original pixels can safely rule out competitors.

## What Changes

- Compare full, direct sparse and conservatively verified sparse scoring on identical synthetic endpoints with fixed Half Search local motion.
- Keep all 289 original displacements. Use sparse costs to bound unseen competitors and fully score at most twelve candidates. Report inconclusive searches and missed rescues separately.
- Compare pixel decisions and regional errors on existing and adversarial pairs. Model worst-case comparisons, traffic and peak storage before recommending further work.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` — evaluate sparse recovery and verify each accepted global decision against the full CPU control.
- `gpu-workload-estimation` — account for sparse screening and bounded full rescoring under the existing budgets.

## Impact

Only opt-in host experiments, C tests, CTest and experiment documentation change. Preserve the installed SDK, default reports, existing Vulkan checks and full scoring reference. This experiment does not select a production algorithm.
