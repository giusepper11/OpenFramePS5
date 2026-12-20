# Proposal

## Why

In seven synthetic parallax regressions, all background loss came from blocks with no independent coarse samples. Replacing the shared seed also damaged other blocks, and the CPU lab still scores global motion at full resolution while the GPU model assumes reduced scoring.

## What Changes

- Compare three inheritance restrictions with fixed shared motion and full-size global scoring.
- Isolate reduced global scoring on the same inputs, then check its interaction with each restriction and half search.
- Reconcile measured host quality with modeled GPU work, traffic and storage. Update the architecture, roadmap and experiment records together.
- Review the pending Vulkan Hybrid plan against the evidence and record which passes to retain, defer or reconsider.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` gains an opt-in paired policy and global scoring comparison.
- `gpu-workload-estimation` gains a separate comparison of the corresponding pipeline costs.

## Impact

Changes affect C99 host experiments, tests, documentation and Vulkan planning. Existing protocols, diagnostics, SDK behavior and default workload rows stay intact. Shader implementation and console measurement remain separate.
