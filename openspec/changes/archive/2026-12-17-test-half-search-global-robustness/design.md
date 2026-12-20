# Design

## Context

The scaled runner already computes compensated full and reduced global
estimates. Its local Half Search field comes from rounded 2×2 reductions.
Existing unit controls check odd shifts on the reduced grid, which become
even shifts at output size. The new comparison starts in output space.

## Goals / Non-Goals

Measure when quantization, exposure and sampling phase affect recovery.
Preserve normal confidence, fallback and sampling rules. Exclude tuning,
new motion estimators, device timing and changes to default reports.

## Decisions

- Add `--stress-half-global` to the scaled runner. Run 127×73 and 320×180
  routinely and 1280×720 only with `--720p`. Use the same 16 case IDs per
  extent, 32 routine pairs and 16 large pairs. Keep the experiment separate
  from the existing policy matrix and crop export.
- Define D as B minus A in output pixels. Render a padded deterministic
  texture at coordinates x, x−D/2 and x−D for A, reference and B respectively,
  with both axes evaluated in doubled integer coordinates. Use independent
  fixture-side bilinear evaluation of the latent texture, apply 0, E/2 and E
  channel offsets, then round to nearest with halves up and clamp to RGB8.
  Do not sample the estimator or average endpoint frames to generate truth.
- Cases 1–8 use a nonperiodic texture with channels in [32,223], zero exposure
  and shifts (0,0), (2,0), (3,0), (−3,0), (0,−2), (0,−3), (2,−2), (3,−3).
  Keep all intended shifts within the common range. Check the full-size
  winner on the unambiguous controls independently of reconstruction.
- Cases 9–12 repeat (3,0) at E = +16, −16, +96 and −96. Pair with case 3.
  Verify both extremes produce saturated pixels and count clipping before
  interpreting exposure error. Do not require exact recovery after clipping.
- Cases 13–16 use (3,0), E = 0 and two phases (origin and one column
  offset) of each of a one-pixel checkerboard and two-pixel vertical stripes.
  The checkerboard collapses to constant full 2×2 averages. The stripes
  alternate between aligned and straddling footprints. Check partial edges
  separately. Interpret tied vectors as ambiguous even when order selects
  the intended shift.
- Reuse the half field once, varying only the global estimate. Retain the
  same 289 shifts in each search grid. Report best and runner-up costs,
  support, ties, reliability and exposure alongside displacement. Never
  force a global route. Include at least one verified global rescue and
  one repeat-A event in the suite. Show when neither path uses global
  motion. Report stationary, local, global and fallback transitions with
  bilateral, A-only and B-only detail for sampled pixels.
- Use an eight-output-pixel border to cover half of the largest reduced
  displacement. Report disjoint interior and border scores, direct RGB
  differences and signed error changes. Rank worst losses per extent
  by frame SAE delta with case ID breaking ties. Report any regression
  or loss of reliability and retain full-size scoring as the control.
  A negative experiment is a valid outcome.

## Risks / Trade-offs

- Repetition can make several displacements observationally equivalent.
  Keep known motion error, confidence and visible error separate.
- The full and reduced grids have different support and reach. Record
  both and avoid attributing every difference to odd displacement alone.
- Synthetic texture behavior cannot establish console quality or timing.
  Preserve the separate GPU validation plan.
