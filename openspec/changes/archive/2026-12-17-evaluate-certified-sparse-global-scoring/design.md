# Design

## Context

See [proposal.md](proposal.md), the [stress results](../../../docs/scaled-motion.md#half-search-global-stress-results)
and [provisional budgets](../../../docs/ps5-architecture.md#provisional-budgets).
The full estimator in `tests/quality/hybrid.c` minimizes RGB absolute
residuals with one additive offset per shift. The scaled lab currently
computes the full control during local setup.

## Goals / Non-Goals

**Goals** — test whether fewer sampled positions preserve trustworthy
global recovery and quantify the cost of abstaining. Keep the original
signed ±8 grid, lower median, tie order and confidence thresholds.

**Non-Goals** — no tuning on withheld scores, new local estimator,
temporal state, Vulkan port, SDK change or console performance claims.

## Decisions

### Compare sampling strategies on the same midpoint support

Add standalone `--compare-sparse-global` to the scaled runner and workload
report. Separate local preparation from control scoring so neither sparse
path can read the full table, reference, masks or fixture identity. Reuse
one Half Search field. Keep the full oracle and its cost outside candidate
budgets. Recompute finalist costs from endpoints.

Let N = (W−8)(H−8) be the full common interior. Enumerate 2×2 cells from
(4,4), with M = ceil((W−8)/2) × ceil((H−8)/2). Select one midpoint per
cell, using the same positions for all shifts. On a partial axis use the
sole valid coordinate. Use the existing signed floor convention to map
midpoints to endpoints. Each sparse histogram contains 3M channel samples.

A preliminary synthetic CPU probe compared displacement, exposure,
reliability and minimum multiplicity with full scoring. Fixed top-left
sampling differed in 9/48 stress pairs and rotating phases in 2/48,
all on rejected estimates. A deterministic hash matched those four
fields on 48 stress and 72 layered pairs. This exploratory result covers
neither RGB nor certified recovery. Reproduce it with automated checks.
Reduced-grid refinement around a few winners also fits the model, but
averages can erase a phase and give no lower bound for omitted odd shifts.

For zero-based cell (c,r), use unsigned 32-bit wraparound. Start with
v = (c × 0x9e3779b1) XOR (r × 0x85ebca77) XOR seed. Replace v with
(v XOR (v >> 16)) × 0x7feb352d. The low two bits of v XOR (v >> 15)
give x then y offsets. Freeze seed 0 for the primary experiment. Repeat
with seed 0x51ed270b for sensitivity because the texture uses similar
constants. Compare fixed phase 0 and phase (c mod 2) + 2(r mod 2)
on stress inputs as diagnostic controls. Never select a seed per scene.

### Prove sufficient confidence before using a global vector

The direct baseline uses the sparse histogram with 3M confidence samples.
For the certified method rank sparse raw costs by (cost, dy, dx). For
every offset E the sparse residual sum is at most the full sum at E.
Taking minima over the same E domain preserves that inequality, even
when the medians differ. Scaling sparse costs up would invalidate it.

Rescore candidates in order over N positions, up to twelve. After each,
let B and C be the best and second complete costs seen, U the smallest
remaining sparse cost, and L = min(C,U). Missing competitors have infinite
cost. Use S = 3N and compare in checked wide arithmetic.

- Accept only if B ≤ 9S and either L ≥ B + 2S or B = 0 and L > 0.
  All competitors then cost strictly more and the full confidence rule
  holds. Use the winning full displacement, exposure and cost.
- Reject on two complete zeros or min(B,U) > 9S. Otherwise continue.
  At the cap report inconclusive if neither decision is proven.
- For rejected or inconclusive estimates preserve stationary and trusted
  local decisions and repeat A on unsupported changed pixels. Never
  invoke unrestricted scoring as a rescue. Report L as a bound, observed
  ties separately and the oracle's exact diagnostics only in its own row.

Twelve covers more contenders than eight and fits even the odd routine
extent. Cap work at 289M + 12N, including reads of previously sampled
positions. Reject unsupported extents before prediction if this exceeds
floor(3 × 289N / 10). At 720p, 1080p and 2160p the maxima are 76,302,192,
172,684,192 and 694,764,592 comparisons (29.15% rounded). Model a serial
top-13 selection (twelve indices plus first omitted, with costs), generated
coordinates and streamed finalist scores. Account for ranking operations,
table reads, temporary storage and the existing slot lifetimes separately.
The bound concerns pixel comparisons only. Model 2160p with checked 64-bit
totals without extending the CPU image runner beyond 720p.

### Decide from paired outcomes

Use 16 stress and 12 layered targets in both layered orientations
(16 + 24 per extent). Run 127×73 and 320×180 routinely, 1280×720 only
with `--720p`. Report by case and seed. Reconcile frame RGB SAE, gains,
losses, equal-error changes, fallback, route transitions and eight-pixel
border/interior. Retain separate foreground, background, HUD, ring and
one-sided strip scores where defined. Keep overlapping masks separate.
Rank worst SAE increases by extent, then stable suite, case and orientation.

Add independent flat RGB 128 scenes with one RGB 224 marker translated
by (+3,0) near the center at each cell phase. Translate on a padded
constant field and render the withheld half position independently.
Also test an exactly periodic field and a displaced small patch over a
static background. Include a constructed cost table where only an
unexamined zero bound prevents acceptance. These distinguish missed
evidence from proven ties. Count unused reliable estimates separately.

Advance only to further testing if both seeds meet comparison, block and
peak budgets, every certified acceptance agrees with full scoring, all
six previously lost stress cases recover at each extent, and no pair
increases frame or named-region SAE or loses a full-control pixel rescue.
A failed gate means hold. Publish per-case differences even when totals
cancel. Inconclusive decisions on unused motion must remain visible.
Direct sparse scoring is diagnostic only. Completing the study does not
require a positive result.

## Risks / Trade-offs

- Loose bounds on mixed motion → report missed rescues and actual finalist counts.
- Shared texture patterns → use the second seed and independent marker controls.
- Irregular reads and ranking overhead → distinguish model counts from
  measurements and defer device conclusions.
