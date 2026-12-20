# Design

## Context

The original eight color-only fixtures have 23 eligible pairs. Phase 3
leaves only 24 wrong pixels, all at diagonal corners. Keep this group
fixed and analyze new scenes separately.

## Goals / Non-Goals

Measure half-pixel reconstruction and ambiguous motion without reference
leakage. Stay within the private fixed-size lab. Confidence is a discrete
motion diagnostic, not a probability. Exclude GPU work, speed claims and
learned models.

## Decisions

- Render from absolute time. Use a high-detail texture moving (1.5,-0.5)
  pixels per step. Derive low contrast, seeded noise, changing brightness
  and translucent overlay controls from the same movement. Add alternating
  columns, overlapping opaque objects in opposite motion and a large
  foreground layer with independent background motion.
- Search integer endpoint differences D in [-8,8] on each axis for each
  8 by 8 block, using the existing four-pixel interior margin. Compare
  RGB SAD at A(p-floor(D/2)) and B(p+ceil(D/2)). Comparing original
  texels avoids favoring candidates blurred by resampling. Track best
  and runner-up costs including ties.
- Use ambiguous confidence for a gap below two levels per channel,
  strong for remaining winners with mean residual at most six levels,
  weak otherwise. These conservative fixed thresholds are experimental.
  They avoid treating repeated exact matches as reliable. Export the
  block class at each pixel regardless of the final sampling decision.
- Copy the adaptive result and revisit fallback only. For a strong block
  sample A(p-D/2) and B(p+D/2) with bilinear weights, round each to
  nearest with ties up and average down. Keep fallback when either
  footprint is outside. Blend unwarped endpoints down on weak or
  ambiguous holes or if projected mean channel difference exceeds 12.
  This guards against isolated outliers. Global replacement would risk
  stationary details and one-sided visibility.
- Append resampled, blended, strong, weak and ambiguous columns to the
  protocol 3 report. Populate these five only on robust full rows.
  Use cyan and yellow for the two new decisions, green, orange and
  purple for confidence. Prefix files with v4_ and add robust,
  robust_error, robust_decision and robust_confidence.

## Risks / Trade-offs

- A periodic texture can fool stationary selection. Include a case
  with identical endpoints and a completely different midpoint.
- Large blocks mix layers. Report failures and confidence separately
  from actual error. Preserve the previous five controls.
- Exhaustive search costs CPU time. Keep this a deterministic quality
  reference and defer backend selection.

## Migration Plan

Opt into protocol 4. Selecting 3 restores the preceding comparison.
