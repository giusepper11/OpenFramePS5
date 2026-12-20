# Design

## Context

The [proposal](proposal.md) asks what refinement buys over half search.
The existing lab provides 17 synthetic scenes, integer scoring and cut
handling. The workload model compares search costs at larger extents.
This first quality experiment uses the lab's native 64×48 fixtures.

## Goals / Non-Goals

Isolate the effect of local search on identical outputs and make damage
visible. Keep full search as a control and withheld RGB as ground truth.
Exclude history, Hybrid patch recovery, new GPU passes, renderer changes
and conclusions about game quality, PS5 timing or larger resolutions.

## Decisions

### Use a separate host runner

Build `openframe_motion_quality [--dump DIR]` with the existing test-only
quality support. This keeps protocol 5's seven-method contract and image
names stable. Reuse fixture generation, planner, region definitions,
integer scoring, motion ranking and half-pixel sampling. Keep reference
images and masks exclusively on the scoring side. Validate the pair before
writing any output. Skip the marked cut before estimation.

### Change only motion estimation

Use 8×8 blocks at each search level. For full search use the existing
Robust block estimator. For coarse search average each aligned 2×2 RGB
footprint per channel with (sum + 2) / 4. Search all 289 integer A-to-B
displacements in [−8,8]² on the 32×24 inputs. Each of 12 coarse records
supplies four of the 48 output blocks. Double the coarse displacement
without interpolation. Half uses that vector directly. Hierarchical
evaluates offsets [−1,1]² around it on the original pair.

Rank RGB absolute differences at A(p−floor(D/2)) and B(p+ceil(D/2)).
For each block use only positions valid for every candidate in its set.
On empty common support, mark the estimate unsupported. Visit candidates
in ascending dy then dx, retain the first minimum and record ties.
Apply the same per-channel confidence thresholds at each scale. Test
refinement with injected seeds independently of coarse estimation.
Record signed displacements and ambiguity for focused controls. A doubled
seed can reach ±16 while full search stops at ±8. Report fast-motion
controls separately to avoid attributing range differences to refinement.

### Share one reconstruction path

Use the same stationary test, confidence policy and half-pixel rounding
for all fields. Preserve identical endpoint colors at their original
position. For changed pixels take a strong block shift, otherwise use a
reliable global exposure-compensated estimate computed once on the
original pair. Use the same global record across variants. Count global
rescues separately so they cannot hide a weak field. This shared control
differs from the workload model's scaled global search.

Sample A and B at p∓D/2. Average two complete RGB samples rounding down.
For one complete footprint use its color, applying half the signed exposure
correction for global recovery as in protocol 5. With no usable estimate or
footprint, repeat unwarped A. Count stationary, bilateral, A-only, B-only
and fallback decisions exactly once per pixel. Track global use separately.

### Keep visual inspection reproducible

Write ordered CSV keyed by scene, endpoint indices, target, method and
region with source times, sample count, SAE, SSE and maximum absolute
error. Include decision counts only on full rows. Per method expect
100 full/interior rows plus 6 HUD, 6 split and 9 occluder rows.
Export one 256×96 P6 panel per eligible target as
`motion_<scene>_<target>.ppm`. Top row left to right shows reference,
full, half and hierarchical. Below show black then the three raw absolute
errors in matching order. Use nearest-neighbor enlargement for inspection.

### Decide from paired results

Compare hierarchical minus half SAE per target and region. Rank worst
regressions and best gains by MAE difference with stable scene/target
tie ordering. Pool channel counts before division. Keep repeated texture
visible and report sensitivity to its removal separately. Inspect static,
odd motion, HUD ring, both occlusion strips, thin crossing edges and the
largest regressions. Include reversed occluder and faster signed translation
controls apart from the 50-pair totals.

Recommend refinement for larger tests only if exact controls pass, pooled
full-frame SAE falls and no individual HUD, ring or occlusion strip
regresses. Keep half on a tie. Report mixed results explicitly and
investigate any protected-region regression before promotion. A negative
result is a valid experiment.

## Risks / Trade-offs

- Coarse averaging can erase detail. Inspect worst crops alongside totals.
- Small images amplify borders. Separate interior and full scores and
  reserve larger fixtures for the next scaling experiment.
- A global rescue can mask local errors. Compare field-level controls and
  rescue counts alongside the final panels.
