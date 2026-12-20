# Proposal

## Why

Seven of the 24 synthetic parallax background regressions came entirely from background-only output blocks and one also involved mixed blocks. A shared coarse estimate can reflect neighboring motion, but clipping and endpoint coverage can also leave a background block with little independent evidence.

## What Changes

- Trace how each of up to four output blocks contributes to the shared coarse match and which endpoint layers supply its samples.
- Compare the current result with a diagnostic replay using only each block's own coarse evidence. Separate disagreement from ties and missing support.
- Measure changes in refinement, inheritance, sampling and background error on the existing paired synthetic cases. Keep half search as baseline and full-resolution global scoring fixed.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` gains a reproducible comparison of shared and per-block coarse evidence.

## Impact

Only the opt-in CPU lab, C tests and experiment documentation are affected. The experiment leaves the default estimator, installed SDK, coarse global scoring research and pending Vulkan synthesis work unchanged.
