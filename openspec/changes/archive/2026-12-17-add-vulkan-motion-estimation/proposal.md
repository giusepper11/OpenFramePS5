# Proposal

## Why

The offscreen Vulkan parity runner validates reconstruction with supplied offsets. Measuring motion independently on the GPU and matching the Hybrid CPU reference will establish the inputs needed for a later synthesis experiment.

## What Changes

- Add Vulkan compute passes for the Hybrid reference's 8×8 block search, exposure-compensated global candidate scoring, and deterministic global winner reduction.
- Compare local and global displacements, integer costs, runner-up gaps, ties, and confidence with the existing CPU estimators on the same 50 eligible synthetic protocol 5 pairs and focused motion controls.
- Require synchronization-validated runs on Mesa Lavapipe and an NVIDIA GeForce RTX 3080, with exact field comparisons and device-specific host evidence.
- Defer visibility, temporal tie resolution, and Hybrid synthesis to a later change.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` gains offscreen Vulkan motion-estimation parity requirements for local blocks and global candidates.

## Impact

The changes affect the opt-in runner and shaders in `tests/vulkan`, the CPU reference and tests in `tests/quality`, and the Vulkan experiment documentation. The runner uses the existing Vulkan build option and Docker service. The public C99 SDK and the lab's protocol outputs retain their existing contracts.
