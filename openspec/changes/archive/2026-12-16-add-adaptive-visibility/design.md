# Design

## Context

The private C99 lab already estimates midpoint shifts per 8 by 8 block.
It has exact two-sided matches, one-sided border handling and an explicit
fallback. The scorer alone owns the visibility rectangles and reference.

## Goals / Non-Goals

Recover background visible in one endpoint while retaining all supported
local pixels. Keep the public SDK, prior protocols and fixtures unchanged.
Depth, subpixel sampling, GPU execution and temporal history are out of scope.

## Decisions

- Reuse the deterministic local pass. For each two-sided match at p with
  shift d, mark A(p-d) and B(p+d) as claimed in two bits per coordinate.
  Rebuild claims each call in bounded private storage. Freeze them before
  resolving holes so traversal order cannot propagate a guess.
- At a fallback pixel require a strict majority among supported shifts
  within two blocks on each axis, with at least two votes for the winner.
  A five-block span gives context beyond a small moving layer. A single
  global translation loses independent motion. Nearest-block selection
  can assign foreground motion to a newly uncovered background pixel.
- Require two in-bounds projected positions and exactly one claim. Use
  the unclaimed sample at the winning shift. The claimed sample already
  explains a different visible point. Preserve fallback for weak support,
  ties or ambiguous coverage. Blending conflicting layers can mix colors
  from different surfaces. Always picking B reverses the bias of copying A.
- Keep the existing CSV layout and five colors. Use the same image names
  under a new prefix with adaptive, adaptive_error and adaptive_decision
  roles. Recompute local independently to keep each method self-contained.

## Risks / Trade-offs

- A large foreground can dominate the vote. Test reversal and a transformed
  input, and report per-strip errors separately from the full image.
- Repetition and noise can invalidate exact color matches. Unresolved
  samples stay scored. Perfect synthetic strips cannot establish general
  visibility accuracy.
- The second pass costs CPU time. This experiment compares quality only.

## Migration Plan

Use protocol 3 explicitly. Select protocol 2 for the original four-method
report or omit the option for the original three-method report.
