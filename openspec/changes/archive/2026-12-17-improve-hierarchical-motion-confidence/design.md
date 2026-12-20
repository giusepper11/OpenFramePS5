# Design

## Context

The [paired report](../../../docs/motion-quality.md) and
`test_sensitive_regions` capture two distinct failures. Near corners,
clipping leaves few pixels for ranking nine shifts. At an occlusion the
same shift can win at both scales while a mixed block raises its residual.
The existing comparison is the control for this experiment.

## Goals / Non-Goals

Change local confidence selection alone. Preserve candidate costs, signed
displacements, tie order, stationary handling, global estimation, sampling
and exposure rules. Keep this experiment stateless and CPU-only. Exclude
new search passes, history, larger resolutions, Vulkan and SDK changes.

## Decisions

### Keep evidence from both scales

Record the number of common valid pixel positions used to score all nine
candidates in each 8×8 refinement block. Use the existing clipped bounds.
Keep coarse and refined displacement, best and runner-up costs, tie count
and confidence immutable. Compute a separate effective confidence for the
candidate. The predictor has no access to fixture identity or scoring data.

### Test two independent corrections

Start with a minimum of 16 common pixels, one quarter of a block. This is
a synthetic hypothesis. Test 15, 16 and 17 positions and report sensitivity
at 8 and 32. Use pixel counts before multiplying by three color channels.

1. **Sparse border support.** Empty support cannot yield strong motion.
   Below the minimum, veto promotion of a non-strong seed to strong.
   Route rejected matches through existing global recovery and fallback.
   This avoids allowing a large normalized gap over a tiny patch to
   override coherent motion. Keep independently supported odd shifts.
2. **Coarse agreement.** At or above the minimum, allow inheritance only
   for a strong seed and a weak, unique refined winner at exactly the same
   displacement with a sufficient runner-up gap. Apply the existing weak
   versus ambiguous distinction. A tied or conflicting result cannot
   inherit. Preserve strong refined matches on their own evidence.

Compare neither correction, each alone and both together on the same
inputs. Avoid relaxing the residual threshold globally. That would
conflate the two effects and admit unrelated weak matches. Keep rejection,
inheritance and unchanged block counts disjoint and totaling 48. Count
global rescues separately from the five sampling decisions per pixel.

### Preserve the original report

Use an explicit `openframe_motion_quality --confidence [--dump DIR]`
mode. Reuse traversal, validation and scoring. Leave the default methods,
headers, filenames, bytes and archived tests unchanged. In the new mode,
order columns as reference, half, original hierarchical and corrected
hierarchical, with corresponding raw absolute errors below. Use
`confidence_<scene>_<target>.ppm` to avoid collisions. Record policy
counts on full rows and keep isolated experiments in separate test output.

### Decide from paired evidence

Test the known corners and B-only strip against the limits in the delta
spec. Compare each HUD, ring and one-sided strip separately with half.
Report changes against original hierarchical as well, including the three
foreground scores, split and parallax gains, worst cases and reversed
occluder. Keep signed ±12 controls and reversed pairs outside corpus totals.
Check pooled SAE with and without repeated texture. Recommend advancement
only when both corrections pass and all protected-region and exact controls
hold. Preserve half as the baseline if a criterion fails.

## Risks / Trade-offs

- Sparse support can still represent real motion. Exercise mirrored borders,
  exact translations and injected odd shifts, including non-corner blocks.
- Inheritance can hide competing layers. Check conflicting and tied shifts,
  reversed endpoints and crossing edges. Inspect new artifacts even if
  pooled SAE improves.
- Known fixtures can bias tuning. Freeze the initial rule before comparison,
  label exploratory variants separately and document remaining failures.
