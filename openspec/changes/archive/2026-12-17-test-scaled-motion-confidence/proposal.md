# Proposal

## Why

In the 64×48 synthetic parallax control, inherited motion improves the
foreground while damaging the background. Test whether that trade-off
persists across orientations, partial blocks and larger native inputs
before changing confidence or moving to GPU work.

## What Changes

- Compare half, original hierarchical and corrected hierarchical motion
  on independently rendered 127×73, 320×180 and opt-in 1280×720 inputs.
- Reproduce the original and mirrored parallax case with per-layer error,
  block decisions and a comparison with inheritance disabled.
- Export paired lossless crops and report the worst changes separately
  by extent, orientation and region. Keep the 16-position rule fixed.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interpolation-evaluation` gains a variable-size CPU comparison with
  partial-block controls and per-layer parallax diagnostics.

## Impact

Keep the runner and fixtures under `tests/quality`. Add reproduction
instructions and a decision to the roadmap. Preserve the existing lab
outputs, workload model, SDK, Vulkan tests and pending synthesis change.
