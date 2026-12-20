# Design

## Context

The robust reference keeps every supported adaptive pixel. Its block
confidence measures texture agreement, so a strong block can still have
missing samples. Weak blocks can represent multiple independently moving
layers. A universal switch to global motion damages parallax.

## Goals / Non-Goals

**Goals:** Keep the 47-pair comparison reproducible, isolate the effects
of recovery steps and provide inspectable inputs for future GPU work.

**Non-Goals:** Public API changes, GPU execution, presentation and console
performance claims.

## Decisions

- Reuse robust pixels, decisions and confidence as the starting point.
  Search full endpoint displacements on common interior support. Minimize
  absolute residual after removing the median signed RGB difference.
  The median limits the influence of small independently moving regions.
- Require global support and a cost margin to replace uncertain samples.
  Preserve strong local reconstructions. Use a complete single footprint
  with half the estimated brightness correction at borders. Keep holes
  visible when neither footprint exists.
- For one-sided choices on a stationary background, check if just one
  endpoint belongs to a moving patch in the opposite frame. Use the other
  endpoint at its original coordinates. Avoid feeding changes back into
  the same pass.
- Store only a fresh reliable shift and timing per sequence. Compare it
  with tied candidates on the next pair. A six-column periodic texture
  with a moving cue exercises both tie resolution and expiry. The original
  alternating columns remain an unobservable control.
- Add a source map independent of the final decision and local confidence.
  Keep protocol 4 as the comparison oracle for shared images and rows.
- Prepare Vulkan around explicit buffers for costs, visibility, decisions
  and outputs. Use integer parity on small kernels before dispatching
  search and synthesis. Keep ownership and synchronization in the backend.

## Risks / Trade-offs

- Global offsets can hide layer boundaries. Compare per-scene outcomes
  and report the cost of rejecting ambiguous motion.
- History can move stationary stripes incorrectly. Require timing continuity,
  current evidence and a single use before expiry.
- Exhaustive median search is expensive. Treat it as a correctness reference
  until a separate compute experiment quantifies alternatives.
