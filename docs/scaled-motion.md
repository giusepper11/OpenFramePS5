# Scaled motion confidence

Synthetic host RGB8 inputs only. Coordinates start at the upper left.
Each extent uses the same pixel velocities. Targets are fixture IDs,
each with independent times 100, 101 and 102 us. Only endpoints enter
the estimator. Reflect all three images and the scorer mask by writing
column x to W−1−x, then estimate again.

- Targets 1–4 use parallax. The exclusive right edge is
  8(floor(W/8)−1) plus 0, 1, 4 or 7 respectively. The foreground spans
  floor(W/2) columns and rows [floor(H/6), H−floor(H/6)).
  It moves +3 pixels per tick against background motion −1.
- Target 5 places the original 12×12 white crosshair and two-pixel
  ring at (floor(W/2), floor(H/2)) over motion +2.
- Target 6 centers a 16×16 occluder moving +2 over motion −2.
  Four background columns on its right are visible only in A,
  four on its left only in B. Reflection preserves endpoint labels.
- Targets 7–12 repeat the geometry with a second texture. No random
  generator is used. Seed both background coordinates with +64 after
  undoing motion relative to the midpoint. For coordinates u,v use
  (17u,29v,7u+13v+96q) modulo 256 where q is the checker parity
  of 4×4 tiles. The second texture uses 31u,11v and 7×7 tiles.
  Object-local coordinates i,j give (24+4j,96+3i,240) modulo 256.

## Reproduce

From the repository root with CMake and a C99 compiler, run

```sh
cmake -S . -B build/scaled-host -DCMAKE_BUILD_TYPE=Release
cmake --build build/scaled-host --target openframe_scaled_motion
mkdir -p build/crops
build/scaled-host/openframe_scaled_motion --crops build/crops > build/routine.txt
build/scaled-host/openframe_scaled_motion --720p --crops build/crops > build/large.txt
ctest --test-dir build/scaled-host -R scaled_motion --output-on-failure
```

To isolate inheritance, run the same synthetic cases with an additional
report. Compare each pair of text files byte for byte.

```sh
runner=build/scaled-host/openframe_scaled_motion
"$runner" --diagnose-inheritance > build/diagnosis.txt
"$runner" --diagnose-inheritance --crops build/crops > build/diagnosis-crops.txt
"$runner" --720p --diagnose-inheritance > build/diagnosis720.txt
"$runner" --720p --diagnose-inheritance --crops build/crops > build/diagnosis720-crops.txt
cmp build/diagnosis.txt build/diagnosis-crops.txt
cmp build/diagnosis720.txt build/diagnosis720-crops.txt
```

To replay corrected search with independent coarse evidence, run

```sh
runner=build/scaled-host/openframe_scaled_motion
"$runner" --diagnose-shared-motion > build/shared.txt
"$runner" --720p --diagnose-shared-motion > build/shared720.txt
```

Add `--diagnose-inheritance` or `--crops build/crops` to either command.
Lines starting with `diag` group clipped 8×8 output blocks by midpoint
layer composition and whether corrected search inherited confidence.
For each layer, delta is corrected minus veto-only RGB SAE. Gain and
loss give pixel count / signed SAE. Equal counts pixels with equal error.
Block traces show veto-only → corrected sampling for the selected crops
and inherited legacy blocks. The global vector is a candidate. A fallback
repeats A. The original crop ranking still uses corrected minus original.

Omit --crops and its directory for text only. The separate --720p run
skips the smaller extents. Each row gives RGB SAE and SAE per channel
sample. Signed deltas subtract the named baseline from corrected.
REVIEW marks a background loss against original or a protected loss
against half. Changed blocks show local, global and fallback counts,
excluding stationary pixels. Gap is runner-up minus best refinement SAD.
All methods share a full-resolution compensated global search. Veto
disables only inheritance. The minimum remains 16 common positions.

For each extent and orientation, maximize corrected minus original
background SAE in one 8×8 block across parallax targets. Break ties by
lowest target, row and column. Clamp the surrounding 24×24 crop to the
frame. P6 files contain the reference, four predictions and four raw
absolute RGB differences, verified on readback.

## Synthetic results

Full-frame SAE / MAE across the twelve targets per orientation. The last
two columns are corrected minus original SAE on the eight parallax targets.
The static frame and the common interior for ±4 horizontal displacement
were exact for all methods at each extent. Controls, including the separate
64×48 regression, are excluded from these scores.

| Extent | View | RGB samples | Half | Original | Corrected | Veto only | Δ object | Δ background |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 127x73 | native | 333756 | 2072158 / 6.2086 | 2211382 / 6.6257 | 2213208 / 6.6312 | 2211382 / 6.6257 | -3240 | 5066 |
| 127x73 | mirror | 333756 | 1865950 / 5.5908 | 2229940 / 6.6813 | 2171344 / 6.5058 | 2229940 / 6.6813 | -4500 | -54096 |
| 320x180 | native | 2073600 | 2054100 / 0.9906 | 3959786 / 1.9096 | 4109888 / 1.9820 | 3959786 / 1.9096 | -23582 | 173684 |
| 320x180 | mirror | 2073600 | 2112722 / 1.0189 | 3955220 / 1.9074 | 4071624 / 1.9636 | 3955220 / 1.9074 | -65458 | 181862 |
| 1280x720 | native | 33177600 | 8640968 / 0.2604 | 33328038 / 1.0045 | 34090062 / 1.0275 | 33328038 / 1.0045 | -107810 | 869834 |
| 1280x720 | mirror | 33177600 | 9032508 / 0.2722 | 33378420 / 1.0061 | 34240998 / 1.0321 | 33378420 / 1.0061 | -340218 | 1202796 |

The corrected method reduced total SAE against original in the 127×73
mirror, yet targets 4 and 10 lost background detail. At 1280×720 the
foreground gains covered only part of the background losses. Veto alone
matched original scores here. Half had the lowest full-frame SAE in all
six comparisons. These results depend on the textures and fixed pixel
velocities and give no PS5 performance estimate.

### Every background regression

Target ID followed by signed SAE change against original in parentheses.
The same losses occur against veto only.

| Extent | View | Targets with increased background SAE |
| --- | --- | --- |
| 127x73 | native | 7 (+2886), 8 (+502), 9 (+2886), 10 (+2886) |
| 127x73 | mirror | 4 (+13606), 10 (+36036) |
| 320x180 | native | 2 (+97762), 7 (+39774), 8 (+36148) |
| 320x180 | mirror | 1 (+47450), 2 (+37816), 3 (+10774), 7 (+48508), 8 (+36148), 9 (+1166) |
| 1280x720 | native | 2 (+515072), 7 (+146122), 8 (+208640) |
| 1280x720 | mirror | 1 (+232290), 2 (+365356), 3 (+126466), 7 (+264296), 8 (+213042), 9 (+1346) |

### Protected regions

All four methods scored the same in each orientation and target.
Corrected minus half was zero throughout. SAE below sums both textures
for one orientation, with identical totals after reflection.

| Extent | HUD | Ring | A-only | B-only |
| --- | ---: | ---: | ---: | ---: |
| 127x73 | 0 | 20216 | 17616 | 18080 |
| 320x180 | 0 | 17992 | 13720 | 13742 |
| 1280x720 | 0 | 18024 | 15582 | 15232 |

### Worst background blocks

Each row of the lossless panel follows the table. From left to right,
read reference, half, original, corrected and veto only, then absolute
errors for the same four methods. Each cell is 24×24 at native size.

![Aligned midpoint predictions and absolute RGB errors](scaled-crops.png)

| Extent | View | Target | Block origin | Block Δ SAE | Crop origin |
| --- | --- | ---: | --- | ---: | --- |
| 127x73 | native | 7 | 72,56 | +2886 | 64,48 |
| 127x73 | mirror | 10 | 0,48 | +9616 | 0,40 |
| 320x180 | native | 7 | 312,120 | +10468 | 296,112 |
| 320x180 | mirror | 7 | 0,120 | +10468 | 0,112 |
| 1280x720 | native | 2 | 1272,288 | +11938 | 1256,280 |
| 1280x720 | mirror | 2 | 0,288 | +11938 | 0,280 |

## Inheritance diagnosis

Across the 48 synthetic parallax cases, 24 background totals increased.
In 16 of these, the increase came entirely from mixed output blocks.
Seven came entirely from background-only blocks. The mirrored 127×73
target 10 combined both. A rule limited to mixed output blocks would
miss those seven cases and most of the eighth loss.

### Contributions by target

Signed RGB SAE changes compare corrected with veto-only. Each cell lists
**mixed foreground / mixed background / pure background**. Pure foreground
and groups without inheritance contributed zero throughout. A dash means
all three changes were zero. Original and veto-only layer totals matched
on these fixtures. Keep the controls separate for future comparisons.

| Extent | Target | Native | Mirror |
| --- | ---: | ---: | ---: |
| 127x73 | 1 | -504 / -524 / 0 | 0 / 0 / -36778 |
| 127x73 | 2 | -864 / -3570 / 0 | 0 / 0 / -21714 |
| 127x73 | 3 | — | — |
| 127x73 | 4 | — | 0 / 0 / +13606 |
| 127x73 | 7 | -360 / +2886 / 0 | -432 / -934 / -18760 |
| 127x73 | 8 | -792 / +502 / 0 | 0 / 0 / -25552 |
| 127x73 | 9 | -360 / +2886 / 0 | — |
| 127x73 | 10 | -360 / +2886 / 0 | -4068 / +2340 / +33696 |
| 320x180 | 1 | — | 0 / 0 / +47450 |
| 320x180 | 2 | -17774 / +97762 / 0 | -7308 / +37816 / 0 |
| 320x180 | 3 | — | -40452 / +10774 / 0 |
| 320x180 | 4 | — | — |
| 320x180 | 7 | 0 / 0 / +39774 | 0 / 0 / +48508 |
| 320x180 | 8 | -5808 / +36148 / 0 | -5808 / +36148 / 0 |
| 320x180 | 9 | — | -11890 / +1166 / 0 |
| 320x180 | 10 | — | — |
| 1280x720 | 1 | — | 0 / 0 / +232290 |
| 1280x720 | 2 | -64332 / +515072 / 0 | -43776 / +365356 / 0 |
| 1280x720 | 3 | — | -203528 / +126466 / 0 |
| 1280x720 | 4 | — | — |
| 1280x720 | 7 | 0 / 0 / +146122 | 0 / 0 / +264296 |
| 1280x720 | 8 | -43478 / +208640 / 0 | -43682 / +213042 / 0 |
| 1280x720 | 9 | — | -49232 / +1346 / 0 |
| 1280x720 | 10 | — | — |

At 720p native target 2, 2,700 background pixels lost 525,921 SAE,
320 gained 10,849 and four tied within inherited mixed blocks. The net
+515,072 exceeds the foreground saving of 64,332. In the separate 64×48
native target 5 control, the four inherited blocks at x=56 switched from
repeating A to local sampling. Background +15,726 and foreground −7,420
give +8,306 against each control.

### Reading the six crops

In each selected block, the refined displacement kept the coarse
foreground motion (+6 horizontally or −6 after reflection). Inheritance
made that motion eligible for local sampling across the block.

- At 127×73 native, local sampling replaced fallback for 40 foreground
  pixels (−360) and 24 background pixels (+2,886). In the mirror crop
  for target 10, all 64 pixels were background and the same switch
  added 9,616. These crops use different targets.
- At 320×180 both crops contain 64 background pixels. Local sampling
  displaced the global background vector (−2 native, +2 mirrored),
  adding 10,468 in each view.
- At 720p the same global-to-local switch saved 1,044 across eight
  foreground pixels and added 11,938 across 56 background pixels per view.

## Shared coarse motion

The synthetic CPU replay keeps full-size global scoring fixed and half
search as the baseline. Within each 16×16 group, unwarped half-size
positions belong to one of four 4×4 quadrants. Each quadrant ranks
the same 289 candidates on its own common support. Double the winning
vector, refine within one pixel and apply the same 16-position policy.
Only scoring reads fixture geometry, midpoint labels and reference RGB.

Rows prefixed `shared` use replay minus shared corrected RGB SAE for
`delta`. Gain and loss count pixels and signed error separately. Equal
means equal error. The separate `shared_vs_original` column reproduces
the earlier comparison. Sum the class rows once per layer. Block rows
are details for the selected groups and inherited legacy blocks.

- Evidence is empty, tied, unique agreement or unique disagreement with
  the ordered shared winner. A shared tie is flagged separately. Empty
  support starts refinement at zero with ambiguous confidence.
- Seed and refined fields give full-size displacement / positions /
  confidence / minimum multiplicity. Change distinguishes a new seed,
  confidence alone and neither. Global ends with its reliability flag.
  Route counts use stationary / local / global / repeat A.
- Margin is shared runner-up cost minus winner cost. Each part uses
  those same candidates on one quadrant. Empty groups have no margin.
  For a different unique winner, competitor lists its cost minus the
  shared winner's cost across siblings in row-major order.
- A and B count foreground / background / mixed footprints for the
  shared winner. Each half-size position samples a clipped 2×2 area
  per endpoint at offsets −floor(d/2) and ceil(d/2) in coarse units.
  These counts describe source coverage independently of midpoint class.

### Background losses

The shared run reproduced 24 regressions in 48 parallax cases. All seven
pure-background regressions and the pure component of the combined case
came from quadrants with **zero common positions**. Clipping removed
their entire contribution. Their neighbors supplied the seed, but there
was no independent winner to contradict it.

The middle column of deltas covers all empty pure-background quadrants,
including ones unaffected by inheritance. The last column includes every
background pixel in the target.

| Extent, view, target | Shared − original, pure | Replay − shared, empty pure | Replay − shared, all BG |
| --- | ---: | ---: | ---: |
| 127×73 mirror 4 | +13606 | +82104 | +79944 |
| 320×180 native 7 | +39774 | −39774 | −36766 |
| 320×180 mirror 1 | +47450 | −47450 | −47450 |
| 320×180 mirror 7 | +48508 | −48508 | −39196 |
| 1280×720 native 7 | +146122 | −146122 | −146122 |
| 1280×720 mirror 1 | +232290 | −232290 | −232290 |
| 1280×720 mirror 7 | +264296 | −264296 | −264296 |
| 127×73 mirror 10, combined | +33696 | +86356 | +73660 |

Mirror 10 also lost 2,340 in mixed blocks for a total of +36,036.
At (8,56) the quadrant agreed on −6 but its confidence fell to weak.
Losing inheritance restored repeat A, saving 2,340 background SAE and
adding 4,068 foreground SAE. At 720p native target 2, empty mixed
quadrants accounted for +515,072 against original. Replay reversed
that amount there, with −492,494 across all background pixels.

### Selected block traces

All six shared paths refined to their horizontal seed with weak
confidence, inherited and sampled locally. Vertical displacement was
zero. Deltas below cover only the selected block, in replay order.

| Extent, view, target | Block | Shared seed | Margin / part | Own seed → refined | Replay sampling | FG / BG delta |
| --- | --- | ---: | ---: | --- | --- | ---: |
| 127×73 native 7 | 72,56 | +6 | 504 / −200 | −2 → −2 | local | 0 / −4640 |
| 127×73 mirror 10 | 0,48 | −6 | 1210 / 0 | 0 → +1 | repeat A | — / −9616 |
| 320×180 native 7 | 312,120 | +6 | 230 / 0 | 0 → −1 | global −2 | — / −10468 |
| 320×180 mirror 7 | 0,120 | −6 | 256 / 0 | 0 → +1 | global +2 | — / −10468 |
| 1280×720 native 2 | 1272,288 | +6 | 192 / 0 | 0 → −1 | global −2 | +1044 / −11938 |
| 1280×720 mirror 2 | 0,288 | −6 | 192 / 0 | 0 → +1 | global +2 | +1044 / −11938 |

Only the first selection had its own samples. Its 16 footprints at
each endpoint split 8 / 4 / 4. The independent −2 winner was strong.
The four costs relative to +6 were +384, +384, −64 and −200, so the
upper siblings reversed the choice. All other selected quadrants had
zero footprints and weak replay refinement. The large losses elsewhere
in the 127×73 mirror runs show why removing sharing everywhere remains
unjustified. Empty evidence cannot resolve the underlying motion.

In native 64×48 target 5 the four inherited blocks at x=56 also had
empty support. At y=8,16,24,32 the zero seed refined to −1,0,−1,−1
respectively. Repeat A replaced local +6, adding 7,420 foreground and
saving 15,726 background SAE. This undid the shared +8,306 regression
in those blocks. Across the entire frame replay added 31,530 SAE.
These host results leave the estimator and baseline unchanged.

## Policy comparison

Use the Release build above. The second command explicitly selects 720p.

```sh
runner=build/scaled-host/openframe_scaled_motion
"$runner" --compare-policies > build/policy.txt
"$runner" --compare-policies --720p > build/policy720.txt
```

A withholds inheritance on empty coarse quadrants. B withholds it on
unique strong disagreement. C checks either. All retain the shared
seed, refinement and veto. Each `policy` row gives RGB SAE, stationary /
local / global / repeat-A counts and, for full frames, blocks stopped
by empty support / disagreement. Each comparison lists signed delta /
better pixels / gain / worse pixels / loss / equal pixels. A positive
delta flags a regression against that control. Block rows score only the
selected 8×8 block of the unchanged crop.

### Full-size global scoring

Synthetic host results across 48 parallax targets. Count and worst
background loss use original as reference. Layer sums use corrected
as reference and weight each pixel equally across resolutions.

| Method | BG regressions | Worst BG | BG change | FG change |
| --- | ---: | ---: | ---: | ---: |
| Corrected | 24 | +515072 | 0 | 0 |
| A | 5 | +2886 | −2475478 | +537068 |
| B | 20 | +515072 | −11544 | +1440 |
| C | 1 | +2340 | −2487022 | +538508 |

For the six selected blocks in the trace table order, C changed background
SAE by −2886, −9616, −10468, −10468, −11938 and −11938. B accounts for
the first change and A for the other five. A and C remove the seven pure
losses and the pure component of mirror 10 at 127×73. Its mixed +2340
persists under C. Native 64×48 target 5 returns from 152688 to 144382
with A and C, undoing +8306. B preserves corrected there. HUD, ring
and both one-sided strip totals match corrected for all three policies.

### Global resolution

The same commands emit both scales. The global fields give the signed
output displacement, additive exposure, reliability, common positions
and minimum multiplicity. The first four comparisons use controls at
the same scale. `vs_full` compares with the same local method under
full-size global scoring. The reduced run evaluates 289 shifts after
rounded 2×2 reduction, including partial edge footprints. Its four-pixel
interior margin is in reduced pixels. Doubling ±8 gives ±16 in output
pixels and skips odd displacements. Exposure stays in RGB units.

**Every paired layer delta was zero**, including the worst case. The
following per-target results hold individually for half, original,
corrected, veto, A, B and C in each orientation at each of 127×73,
320×180 and 1280×720. No pixel gained or lost SAE in the comparison.
The policy effects above therefore apply at both scales.

| Targets | Full frame Δ | Each named region Δ | Repeat A count Δ |
| --- | ---: | --- | ---: |
| 1, 2, 3, 4, 7, 8, 9, 10 | 0 | FG 0, BG 0 | 0 |
| 5, 11 | 0 | HUD 0, ring 0 | 0 |
| 6, 12 | 0 | A-only 0, B-only 0 | 0 |
| Separate 64×48 target 5 | 0 | FG 0, BG 0 | 0 |

Across the 72 scaled frames each method at either scale scored HUD 0,
ring 112464, A-only 93836 and B-only 94108 RGB SAE. Repeat-A pixel
counts and total SAE exclude the separate 64×48 pair.

| Method | Repeat A | Total SAE | Worst BG delta vs original |
| --- | ---: | ---: | ---: |
| Half | 48128 | 25778406 | +608612 |
| Original | 72608 | 79062786 | 0 |
| Corrected | 70176 | 80897124 | +515072 |
| Veto | 72608 | 79062786 | 0 |
| A | 70560 | 78958714 | +2886 |
| B | 70432 | 80887020 | +515072 |
| C | 70816 | 78948610 | +2340 |

These fixtures have even endpoint displacements. Equal error on this
corpus leaves odd motion, texture aliasing and real footage unresolved.

## Half Search global stress fixtures

Synthetic RGB8 frames at 100, 101 and 102 us sample a procedural texture
at (2x,2y) − tD in doubled coordinates for t = 0,1,2. D is B minus A in
output pixels. The hash in `half_global.c` extends beyond all edges with
a 16-pixel coordinate bias and channels in [32,223]. Bilinear samples
receive tE/2 additive RGB levels per channel, rounded nearest (halves up)
and clamped to [0,255]. All offsets are integral, so rounding the sample
before adding the offset is equivalent. Clipping counts channels outside
the range before clamping, separately for the withheld midpoint and B.

Cases 1–8 use D = (0,0), (2,0), (3,0), (−3,0), (0,−2), (0,−3),
(2,−2), (3,−3) at E = 0. Cases 9–12 repeat case 3 with E = +16,
−16, +96 and −96 respectively. Only the last two saturate.

Cases 13–16 repeat case 3 with levels 32 and 223. Cases 13/14 alternate
every pixel in both axes and 15/16 alternate every two columns. Each
pair starts at phase zero (dark origin), then samples one column to the
right. Full checkerboard footprints average to 128. Stripes align in A
for 15 and in B for 16, otherwise they straddle two bands. Partial edges
average only available texels.

Use the Release build above. This standalone mode excludes policy reports
and crop export. Each pair shares one Half Search field. Both searches
test 289 shifts on a common interior per grid (four grid pixels inset).
Full reach is ±8 output pixels, reduced reach ±16 in steps of two.
Support counts positions before RGB channels. The eight-output-pixel
border and remaining interior partition the frame. Nonempty transitions
split local and global sampling into both endpoints, A only and B only.
Fallback repeats A. Gains are negative and losses positive RGB SAE changes.

```sh
runner=build/scaled-host/openframe_scaled_motion
"$runner" --stress-half-global > build/stress.txt
"$runner" --stress-half-global --720p > build/stress720.txt
```

### Half Search global stress results

**Hold reduced global scoring.** Six cases regressed at every extent,
ten matched and none improved. The table gives full / reduced RGB SAE
and (reduced − full) for each synthetic CPU pair. Compare within columns
because the pixel counts differ.

| Case | 127×73 | 320×180 | 1280×720 |
| ---: | ---: | ---: | ---: |
| 1 | 0 / 0 (+0) | 0 / 0 (+0) | 0 / 0 (+0) |
| 2 | 0 / 0 (+0) | 0 / 0 (+0) | 0 / 0 (+0) |
| 3 | 0 / 1563578 (+1563578) | 0 / 9694550 (+9694550) | 0 / 154887484 (+154887484) |
| 4 | 0 / 1560229 (+1560229) | 0 / 9692144 (+9692144) | 0 / 154838577 (+154838577) |
| 5 | 0 / 0 (+0) | 0 / 0 (+0) | 280 / 280 (+0) |
| 6 | 0 / 1552736 (+1552736) | 0 / 9687416 (+9687416) | 0 / 154704384 (+154704384) |
| 7 | 465 / 465 (+0) | 377 / 377 (+0) | 588 / 588 (+0) |
| 8 | 1769 / 1443827 (+1442058) | 1495 / 8977005 (+8975510) | 1483 / 143706597 (+143705114) |
| 9 | 0 / 1573662 (+1573662) | 0 / 9756270 (+9756270) | 87 / 155864020 (+155863933) |
| 10 | 0 / 1571540 (+1571540) | 0 / 9746342 (+9746342) | 0 / 155750304 (+155750304) |
| 11 | 1887797 / 1887797 (+0) | 11716770 / 11716770 (+0) | 187411495 / 187411495 (+0) |
| 12 | 1879782 / 1879782 (+0) | 11679196 / 11679196 (+0) | 186795365 / 186795365 (+0) |
| 13 | 2656143 / 2656143 (+0) | 16502400 / 16502400 (+0) | 264038400 / 264038400 (+0) |
| 14 | 2656140 / 2656140 (+0) | 16502400 / 16502400 (+0) | 264038400 / 264038400 (+0) |
| 15 | 3994779 / 3994779 (+0) | 24753600 / 24753600 (+0) | 396057600 / 396057600 (+0) |
| 16 | 3973755 / 3973755 (+0) | 24753600 / 24753600 (+0) | 396057600 / 396057600 (+0) |

- Cases 3, 4, 6, 8, 9 and 10 lost global reliability on the reduced
  grid. Its even vectors missed odd components by one pixel. Full scoring
  recovered D and E exactly. Support, reach and averaging also differ
  between grids, so this does not isolate quantization alone.
- Case 9 (+3 horizontal, +16 RGB) ranked worst at all sizes. Border /
  interior losses were 498490 / 1075172, 1316341 / 8439929 and
  5359835 / 150504098. At 720p both estimated +16. Full selected (3,0)
  and reduced selected (2,0) without enough confidence. Repeat A replaced
  918719 bilateral, 1440 A-only and 1440 B-only global samples. All
  921599 changed pixels worsened. One stationary pixel accounts for the
  remaining 87 SAE on both paths.
- Equal scores can hide unused estimates. In cases 1, 2, 5 and 7 both
  estimates were reliable. Neither path used global motion at 127×73 or
  720p. At 320×180 both used it on 0, 1280, 1280 and 1279 pixels
  respectively. No RGB changed between paths.
- In cases 11–12 both paths rejected unique minima after saturation.
  At 720p B clipped 922451 and 921672 channels respectively. Reduced
  exposure was +86 and −86. In cases 13–16 both paths rejected ties.
  Full checkerboards had 144 minima and stripes had 68. Reduced counts
  were 281 and 17 at 127×73 with partial edges, and 289 for both patterns
  at the two even extents. Neither path used global samples in cases
  11–16. Identical predictions there leave substantial error.

Keep full scoring as the quality control. These procedural textures and
fixed displacements do not measure game content, GPU cost or PS5 timing.

## Sparse global scoring

The optional synthetic comparison keeps Half Search local motion and
all 289 original endpoint shifts (−8 through +8 per axis). Split the
common midpoint interior, inset four pixels, into 2×2 cells from (4,4).
All shifts share one position per cell. A final singleton axis uses
its only coordinate. At 127×73 this samples 60×33 of 119×65 positions.

For zero-based cell (c,r), phase bits 0 and 1 select x and y offsets.
Diagnostic phases are 0 and (c mod 2) + 2(r mod 2). The primary and
secondary masks use seeds 0 and 0x51ed270b. With unsigned 32-bit wrap,
start v = (c × 0x9e3779b1) XOR (r × 0x85ebca77) XOR seed, replace v
with (v XOR (v >> 16)) × 0x7feb352d and take the low two bits of
v XOR (v >> 15). Neither seed depends on scene content.

The direct path ranks compensated costs over the sparse support. The
verified path orders those raw costs by cost, dy and dx and rescores up
to twelve shifts from both original frames. For every exposure, omitting
positions can only decrease the absolute error sum. Minimizing both sums
over exposure preserves this bound even if the medians differ.

For S full channel samples, B and C the best and second complete costs
seen and U the first remaining sparse cost, set L = min(C,U). Accept
B ≤ 9S only when L ≥ B + 2S or when B = 0 and L > 0. Use the complete
winner's exposure. Two complete zeros prove ambiguity and min(B,U) > 9S
proves excessive cost. Anything unresolved after twelve trials stays
inconclusive. Both rejection and abstention disable global rescue.
Stationary pixels and trusted local motion take precedence. Unsupported
changed pixels repeat A. Observed ties and L describe the search so far.

### Reproduce the sparse comparison

Use the Release build above. The first run covers 80 base pairs and 12
focused pairs. The second runs 40 base and six focused pairs at 720p.
The workload command in [PS5 architecture](ps5-architecture.md#sparse-global-comparison-budget)
models larger extents independently.

```sh
cmake --build build/scaled-host --target openframe_scaled_motion sparse_tests
runner=build/scaled-host/openframe_scaled_motion
"$runner" --compare-sparse-global > build/sparse-small.txt
"$runner" --compare-sparse-global --720p > build/sparse720.txt
ctest --test-dir build/scaled-host -R scaled_sparse --output-on-failure
```

Rows marked direct0 and direct1 use the sparse winner directly. Verified0
and verified1 use the corresponding mask and full candidate checks. The
header gives the full estimate. Candidate rows give the best estimate
seen, even if unusable. A missing observed second means one trial.
Only the control knows the exact full runner-up and tie multiplicity.
The direct row's second and ties describe its sample. Used counts show
full / candidate global pixels. A missed rescue changes global to fallback.
Hidden counts the subset with identical RGB. Incorrect counts candidate
rescues absent from the control or using a different motion or exposure.
Errors are sums of absolute RGB differences from the withheld reference.

### Sparse results by pair

**Hold verified sparse scoring.** Both seeds accepted only full-control
winners with the same exposure and cost. Both restored the six previously
lost odd-motion cases at each extent. On the 120 base pairs, direct
scoring matched full motion, exposure, reliability and tie multiplicity
for both seeds. Its RGB and route results also matched. Fixed phase
differed on S13–15 at every extent (9/48), rotating phase on S16 at
320×180 and 720p (2/48). All of those estimates were rejected.

Each cell lists **full SAE · verified SAE delta · missed pixels · full
trials**. Results apply to both seeds. A slash in trials separates seed
0 from seed 1. S denotes stress case, L layered target, M mirrored.
F1–4 translate a single 224 marker over flat 128 by (+3,0), with x phase
varying fastest. F5 translates a one-pixel checkerboard. F6 moves a 5×5
patch over static texture. Direct scoring had zero delta and misses on
every row except F1–4, where it matched the verified losses.

| Pair | 127×73 | 320×180 | 1280×720 |
| --- | ---: | ---: | ---: |
| S1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S2 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S3 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S4 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S5 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 280 · 0 · 0 · 1 |
| S6 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S7 | 465 · 0 · 0 · 1 | 377 · 0 · 0 · 1 | 588 · 0 · 0 · 1 |
| S8 | 1769 · 0 · 0 · 1 | 1495 · 0 · 0 · 1 | 1483 · 0 · 0 · 1 |
| S9 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 87 · 0 · 0 · 1 |
| S10 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 | 0 · 0 · 0 · 1 |
| S11 | 1887797 · 0 · 0 · 1 | 11716770 · 0 · 0 · 1 | 187411495 · 0 · 0 · 1 |
| S12 | 1879782 · 0 · 0 · 1 | 11679196 · 0 · 0 · 1 | 186795365 · 0 · 0 · 1 |
| S13 | 2656143 · 0 · 0 · 2 | 16502400 · 0 · 0 · 2 | 264038400 · 0 · 0 · 2 |
| S14 | 2656140 · 0 · 0 · 2 | 16502400 · 0 · 0 · 2 | 264038400 · 0 · 0 · 2 |
| S15 | 3994779 · 0 · 0 · 2 | 24753600 · 0 · 0 · 2 | 396057600 · 0 · 0 · 2 |
| S16 | 3973755 · 0 · 0 · 2 | 24753600 · 0 · 0 · 2 | 396057600 · 0 · 0 · 2 |
| L1 | 247440 · 0 · 0 · 3 | 281724 · 0 · 0 · 11 | 1199506 · 0 · 0 · 5 |
| L1M | 195226 · 0 · 0 · 3/4 | 340346 · 0 · 0 · 11 | 1545572 · 0 · 0 · 5 |
| L2 | 246900 · 0 · 0 · 3 | 312864 · 0 · 0 · 11 | 1486290 · 0 · 0 · 5 |
| L2M | 202752 · 0 · 0 · 3 | 312864 · 0 · 0 · 11 | 1486290 · 0 · 0 · 5 |
| L3 | 213872 · 0 · 0 · 3 | 237492 · 0 · 0 · 10/11 | 1145576 · 0 · 0 · 5 |
| L3M | 215650 · 0 · 0 · 3 | 237492 · 0 · 0 · 11/10 | 1145576 · 0 · 0 · 5 |
| L4 | 212370 · 0 · 0 · 3 | 125410 · 0 · 0 · 8 | 574924 · 0 · 0 · 5 |
| L4M | 207358 · 0 · 0 · 3 | 125410 · 0 · 0 · 8 | 574924 · 0 · 0 · 5 |
| L5 | 8876 · 0 · 0 · 1 | 8908 · 0 · 0 · 1 | 7980 · 0 · 0 · 1 |
| L5M | 8876 · 0 · 0 · 1 | 8908 · 0 · 0 · 1 | 7980 · 0 · 0 · 1 |
| L6 | 37366 · 0 · 0 · 1 | 28540 · 0 · 0 · 1 | 27418 · 0 · 0 · 1 |
| L6M | 37366 · 0 · 0 · 1 | 28540 · 0 · 0 · 1 | 27418 · 0 · 0 · 1 |
| L7 | 285524 · 0 · 0 · 12 | 333456 · +235012 · 4864 · 12 | 1327672 · 0 · 0 · 11 |
| L7M | 233976 · 0 · 0 · 12 | 333456 · +214916 · 4608 · 12 | 1373146 · 0 · 0 · 11 |
| L8 | 293098 · 0 · 0 · 12 | 311092 · +238848 · 4864 · 12 | 1278982 · 0 · 0 · 10 |
| L8M | 232498 · 0 · 0 · 12 | 311092 · +219136 · 4608 · 12 | 1278982 · 0 · 0 · 10 |
| L9 | 243494 · 0 · 0 · 12 | 245458 · +219123 · 4352 · 12 | 1001440 · 0 · 0 · 8 |
| L9M | 242818 · 0 · 0 · 12 | 245458 · +207224 · 4096 · 12 | 1001440 · 0 · 0 · 8 |
| L10 | 236988 · 0 · 0 · 12 | 129100 · +279040 · 4096 · 12 | 545992 · 0 · 0 · 7 |
| L10M | 243200 · 0 · 0 · 12 | 129100 · +279040 · 4096 · 12 | 545992 · 0 · 0 · 7 |
| L11 | 11340 · 0 · 0 · 1 | 9084 · 0 · 0 · 1 | 10044 · 0 · 0 · 1 |
| L11M | 11340 · 0 · 0 · 1 | 9084 · 0 · 0 · 1 | 10044 · 0 · 0 · 1 |
| L12 | 34890 · 0 · 0 · 1 | 30972 · 0 · 0 · 1 | 35144 · 0 · 0 · 1 |
| L12M | 34890 · 0 · 0 · 1 | 30972 · 0 · 0 · 1 | 35144 · 0 · 0 · 1 |
| F1 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 |
| F2 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 |
| F3 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 |
| F4 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 | 288 · +288 · 2 · 12 |
| F5 | 2670048 · 0 · 0 · 2 | 16588800 · 0 · 0 · 2 | 265420800 · 0 · 0 · 2 |
| F6 | 3798 · 0 · 0 · 1 | 3836 · 0 · 0 · 1 | 3710 · 0 · 0 · 1 |

### Why the confidence check abstained

At 320×180, L7–10 in both orientations exhausted twelve trials. Each
seed lost 35,584 global rescues and added 1,892,339 SAE. For L10 native
the best full cost was 1,128,142 and the full runner-up cost 3,233,646.
The first omitted lower bound was only 1,308,352. Its gap of 180,210
fell short of the required 321,984. Repeating A added 279,040 SAE,
the worst frame regression, tied with L10 mirrored. Stable ordering
selects native first. The worst background increase was 301,030 in
both L10 orientations, partly offset by a foreground gain of 21,990.
The largest border increase was 123,406 on L8 native. The largest
interior increase was 173,136 on both L10 orientations. HUD, ring and
one-sided strips had zero delta. No other base pair changed RGB.

At 127×73 the full control rejected all sixteen parallax estimates.
Of those, three searches were inconclusive for seed 0 and eight for
seed 1. The others proved excessive cost. No rescue was lost there.
At 720p all 24 layered estimates were accepted. For S1, S2, S5 and S7
at 127×73 and 720p and S1 at 320×180, reliable global motion went unused.

In each F1–4 pair, the marker did not rule out all unseen competitors.
Both verified searches exhausted the cap. Each missed two rescues, one
without changing RGB. The other added 288 interior SAE. Across all 138
pairs this brings each verified seed to 35,608 missed pixels, 12 hidden.
Neither method produced an incorrect rescue. F5 proved ambiguity and F6
accepted the static background. These synthetic host tests leave device
timing and game quality open.

## Progressive global scoring

Both schedules use the original 289 shifts and four-pixel midpoint margin.
For each interior axis of length L, take floor((2i+1)L/16) for i from 0
through 7. The Cartesian product gives the uniform pilot. The second
schedule first takes the earliest row-major minimum and maximum of each
A channel inside [8,W−8) × [8,H−8), skipping an empty core. Convert each
A coordinate to a midpoint by adding floor(d/2) per component. Deduplicate
within each pilot. After replay, traverse the remaining positions in 64
disjoint phases ordered by (y mod 8, x mod 8) relative to the interior.
This keeps signed odd shifts and covers clipped edge phases exactly.

Sort the 289 raw pilot costs by cost, dy, dx. Fully score the leader.
For each rival, replay its pilot in a fresh histogram and recompute the
lower median and raw compensated RGB SAE after each nonempty batch.
For any fixed exposure, adding samples adds nonnegative error. Minimizing
over all exposures preserves that inequality even when the median changes.
With S = 3N full channel samples and b the best complete cost, stop a
partial rival at b + 2S or higher, or at any positive cost if b is zero.
A later winner only lowers the required bound. Two complete zeros prove
ambiguity immediately. Otherwise finish all unresolved rivals, retaining
canonical order on ties. Accept a unique zero or a winner at most 9S with
gap at least 2S. Only the control reports exact second and multiplicity.
Observed ties count completed shifts. Crossing the budget never ends a search.

### Reproduce progressive scoring

Use a Release host build. The routine command evaluates 92 synthetic pairs.
The explicit 720p command adds 46. Each pair has a full control and both
schedules with the same Half Search field. Only evaluation sees the target
and layer labels. The report checks reliability, accepted displacement,
exposure and cost, then every route and RGB byte. A missed rescue counts
even if repeat A would return identical color. Layers, regions and route
transitions each reconcile independently with frame totals.

```sh
cmake --build build/scaled-host --target openframe_scaled_motion progressive_tests openframe_workload
runner=build/scaled-host/openframe_scaled_motion
"$runner" --compare-progressive-global > build/prog.txt
"$runner" --compare-progressive-global --720p > build/prog720.txt
ctest --test-dir build/scaled-host -R 'scaled_progressive|quality_workload' --output-on-failure
```

### Progressive results by pair

Both schedules reproduced full reliability on all 138 synthetic pairs.
Every reliable displacement, exposure and winning cost matched. Every
row below has zero route changes, missed or incorrect rescues, changed
RGB pixels and frame or region SAE delta for both orders. This includes
the 35,584 previously missed parallax rescues at 320×180 and 24 marker
rescues across sizes, including 12 with identical fallback color.
Repeated routine and explicit 720p reports matched byte for byte.

Each extent has 46 equally weighted pairs. Percentages use the same
extent's full global comparison count. P95 is rank 44 in ascending
order. Traffic includes the [serial histogram model](ps5-architecture.md#progressive-scoring-envelope)
for both sides. Traffic failures count pairs at or above full logical
reads plus writes. These ratios are synthetic work estimates.

| Extent | Order | Mean | P95 | Max | Worst | Over 30% | Traffic failures | Max traffic / full |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| 127x73 | uniform | 19.484% | 67.992% | 71.660% | F3 | 7 | 4 | 143.105% |
| 127x73 | extrema | 13.682% | 30.002% | 30.214% | L9n | 3 | 0 | 66.544% |
| 320x180 | uniform | 14.252% | 67.362% | 69.400% | F2 | 4 | 0 | 81.832% |
| 320x180 | extrema | 8.364% | 19.659% | 23.129% | S12 | 0 | 0 | 32.855% |
| 1280x720 | uniform | 12.648% | 64.218% | 68.078% | F4 | 4 | 0 | 70.874% |
| 1280x720 | extrema | 6.929% | 15.147% | 23.716% | S12 | 0 | 0 | 29.250% |

**Hold both schedules.** Uniform exceeds the comparison target on 15
pairs and the traffic target on F1–4 at 127×73. Extrema resolves all
marker overruns. Its three remaining misses are 127×73 parallax L4m,
L9n and L9m by 38, 4,779 and 4,728 comparisons respectively. It reduces
logical traffic on every pair. Both fit block and peak budgets at all
three modeled output sizes. Neither has a worst-case cost guarantee.

S denotes stress, L layer (n native, m mirrored) and F focused. U is
uniform and E extrema-first. Values count actual comparisons including
pilot and replay. **Bold** exceeds the per-pair limit. The three full
counts are 2,235,415, 15,508,896 and 261,736,896 respectively.

| Pair | 127×73 U | 127×73 E | 320×180 U | 320×180 E | 720p U | 720p E |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| S1 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S2 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S3 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S4 | 44663 | 48110 | 90592 | 94054 | 942592 | 946054 |
| S5 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S6 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S7 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S8 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S9 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S10 | 44663 | 48109 | 90592 | 94054 | 942592 | 946054 |
| S11 | 526151 | 529082 | 3572850 | 3569870 | 62070592 | 62073570 |
| S12 | 559391 | 561093 | 3593418 | 3587008 | 62070592 | 62073570 |
| S13 | 33966 | 34536 | 125824 | 126402 | 1829824 | 1830402 |
| S14 | 33966 | 34536 | 125824 | 126402 | 1829824 | 1830402 |
| S15 | 33966 | 34536 | 125824 | 126402 | 1829824 | 1830402 |
| S16 | 33966 | 34536 | 125824 | 126402 | 1829824 | 1830402 |
| L1n | 638791 | 640127 | 2813536 | 2816659 | 35525192 | 35528355 |
| L1m | 639959 | 640566 | 2801538 | 2802071 | 35553492 | 35556661 |
| L2n | 645703 | 646774 | 2755261 | 2753251 | 35185592 | 35188755 |
| L2m | 649831 | 647801 | 2743263 | 2742099 | 35213892 | 35217061 |
| L3n | 664383 | 666168 | 2605291 | 2606729 | 34421492 | 34424665 |
| L3m | 666407 | 668087 | 2593294 | 2593868 | 34506392 | 34509568 |
| L4n | 668055 | 669133 | 2445060 | 2442229 | 33841342 | 33844521 |
| L4m | **671727** | **670662** | 2438205 | 2437938 | 33869642 | 33872823 |
| L5n | 130370 | 131293 | 660688 | 661503 | 10168392 | 10171772 |
| L5m | 130253 | 131722 | 637576 | 639236 | 10041042 | 10044403 |
| L6n | 202173 | 203341 | 705200 | 705145 | 10168392 | 10171766 |
| L6m | 200631 | 203139 | 666680 | 670051 | 10055192 | 10058565 |
| L7n | 668415 | 668917 | 3051775 | 3048888 | 39656992 | 39646000 |
| L7m | 668303 | 668881 | 3044917 | 3045455 | 39600392 | 39603550 |
| L8n | 669151 | 670485 | 2986644 | 2986338 | 39388142 | 39391309 |
| L8m | 668055 | 668977 | 2988358 | 2989763 | 39331542 | 39334708 |
| L9n | **674327** | **675403** | 2828113 | 2830392 | 38553292 | 38556463 |
| L9m | **674759** | **675352** | 2822114 | 2823537 | 38524992 | 38528165 |
| L10n | 666983 | 668326 | 2665309 | 2667614 | 37944842 | 37948009 |
| L10m | 668647 | 669724 | 2660165 | 2659038 | 37973142 | 37976318 |
| L11n | 142538 | 143744 | 672672 | 676063 | 10635342 | 10638726 |
| L11m | 142538 | 144158 | 664968 | 668352 | 10592892 | 10596256 |
| L12n | 200948 | 203078 | 726602 | 729134 | 10677792 | 10681174 |
| L12m | 201578 | 202226 | 710338 | 712869 | 10621192 | 10624568 |
| F1 | **1519894** | 45809 | **10761393** | 91746 | **168054092** | 943746 |
| F2 | **1506330** | 45809 | **10763145** | 91746 | **168082392** | 943746 |
| F3 | **1601905** | 45809 | **10445267** | 91746 | **178157192** | 943746 |
| F4 | **1588809** | 45809 | **10447093** | 91746 | **178185492** | 943746 |
| F5 | 33966 | 34536 | 125824 | 126402 | 1829824 | 1830402 |
| F6 | 162248 | 163939 | 872120 | 862373 | 15616142 | 15561763 |

All three extrema overruns had an unreliable full winner. At 127×73,
9S is 208,845. L4m scored 380,308 and both L9 orientations scored
367,838. Each progressive search completed one shift and pruned 288.
The current rule still seeks evidence against the complete incumbent.
A separate experiment could stop a rival at 11S when b exceeds 9S.
Any later acceptable winner costs at most 9S, so that rival would leave
at least the required 2S gap. This can change rejected-vector diagnostics.
The experiment above did not use this rule.

## Confidence-bounded extrema-first search

Each new residual adds a nonnegative term for every shared exposure.
Minimizing again cannot lower the raw subset SAE L, even when the lower
median moves. With S = 3(W−8)(H−8), always finish the first shift.
For positive complete best b, stop at L ≥ min(b,9S) + 2S. Any acceptable
winner w costs at most both b and 9S, so the discarded candidate can
neither win nor violate its margin. This remains true for a later winner
since b only falls. At b = 0 retain every zero prefix until it becomes
positive or completes. Two complete zeros settle rejection.

With b = 12S and a later 9S winner, 11S is safe at equality.
11S−1 defeats recovery, so stopping at 9S would be unsound. The C
traces check adjacent costs against sorted full scores separately from
pixel evidence. Only the full path gives exact rejected diagnostics.
Partial leaders, exposure, ties and runner-up costs describe completed
shifts only and can differ on rejection.

### Synthetic adversarial controls

At 127×73 all three use A as the midpoint reference. For the planted
case start from static stress case 1 with B = A. Enumerate the first
row-major channel extrema in the eight-pixel inset and the 8×8 cell
centers independently. For each (−8,−8) pilot midpoint p copy
A[p+(4,4)] to B[p−(4,4)]. Zero pilot cost wins canonical ordering
despite a full cost above 9S. The reliable zero displacement comes later.

For the two ties A is gray 128. B is (127,128,129) or (115,128,142).
Median exposure is zero for every shift. The absolute residual sums
are respectively 2N and 27N = 9S, with N = 7,735 positions.

### Reading the paired report

Rank is one-based in stable pilot order. Changes count replacements
after the first full candidate, including canonical tie corrections.
Cap stops count partial exits where the original predicate would still
continue at that prefix. Before-change counts those before the first
replacement (zero if none occurs). Opportunities count starts with two
finite complete scores b,c where 0 < b ≤ 9S and c−b < 2S. They never
stop processing. Reached lists candidate counts entering phases 0–63
after pilot replay. Depth includes the first complete traversal.

Signed differences subtract extrema-first from the reported path.
Visits include ranking pilots, replay and later positions. With identical
scan and sort, the logical byte difference is 32 per visit difference,
4,088 per reduction difference and 2,044 per started histogram
difference. The C report reconciles these against the workload model.
Margin is floor(3×289N/10) minus actual visits. Diagnostic counters
are excluded from modeled storage. The limit never terminates search.

Run the following from the build directory. Routine output includes
92 frozen pairs and three separate controls. The explicit 720p run
contains only the remaining 46 frozen pairs.

```sh
./openframe_scaled_motion --compare-confidence-pruning
./openframe_scaled_motion --compare-confidence-pruning --720p
```

### Confidence pruning results

Two routine reports matched byte for byte, as did two explicit 720p
reports. Both progressive paths matched exhaustive reliability, accepted
displacement, exposure and cost, every reconstruction route and every
RGB byte on all 138 frozen pairs and all three controls. No hidden
missed rescues occurred. These are synthetic serial CPU observations.

Frozen visits include the pilot. Means are rounded to one decimal,
p95 is sorted position 44 of 46. Traffic is the maximum ratio of
logical reads plus writes to full on the same pair.

| Extent | Path | Mean | P95 | Max | Worst | Limit | Over | Max traffic |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| 127×73 | Extrema | 305852.3 | 670662 | 675403 | L9n | 670624 | 3 | 66.544% |
| 127×73 | Bounded | 217757.3 | 430123 | 464686 | S12 | 670624 | 0 | 49.087% |
| 320×180 | Extrema | 1297108.8 | 3048888 | 3587008 | S12 | 4652668 | 0 | 32.855% |
| 320×180 | Bounded | 1274773.3 | 3048888 | 3066008 | S11 | 4652668 | 0 | 29.300% |
| 1280×720 | Extrema | 18135013.0 | 39646000 | 62073570 | S12 | 78521068 | 0 | 29.250% |
| 1280×720 | Bounded | 17780650.1 | 39646000 | 53923224 | S12 | 78521068 | 0 | 26.325% |

The only overruns were extrema-first at 127×73. L4m went from 38 over
to 257,530 under, L9n from 4,779 over to 240,501 under and L9m from
4,728 over to 240,968 under. All three remained rejected. Each saved
work on 288 rivals. The bound reduced visits and traffic on 18, 2 and 2
pairs in increasing extent order (5,184, 576 and 576 cap-only stops).
The other 116 pairs were unchanged. Neither path replaced a leader,
differed from the full leader or encountered a positive ambiguity
opportunity on the frozen set. Maximum depth was 64 throughout.

Block candidates and peak bytes were respectively 11,560 and 149,872,
69,360 and 929,536, and 1,040,400 and 14,861,056. Both paths retain
the [published storage and local work limits](ps5-architecture.md#progressive-scoring-envelope).

#### Adversarial results at 127×73

Both paths gave identical counts. Full uses 2,235,415 visits and
80,107,064 logical bytes. The visit limit is 670,624. Block and peak
counts match the frozen extent.

| Control | First cost | Final pilot rank | Visits | Margin | Logical bytes | Opportunities |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Planted | 1469717 | 2 | 133198 | +537426 | 18151832 | 0 |
| Low tie | 15470 | 5 | 2254196 | −1583572 | 158141912 | 287 |
| 9S tie | 208845 | 5 | 2254196 | −1583572 | 158141912 | 287 |

The planted leader lost immediately to (0,0) at cost 12,706. No
cap-only exit occurred before replacement or later. Each positive tie
had one canonical tie correction, no cap exits and all 289 candidates
reaching every phase. Both rejected recovery and exceeded both cost
limits. The 18,781 pilot visits add to 289N. These failures keep
deployment on hold despite the frozen pass.

#### Frozen pairs

E and B are extrema-first and bounded visits. Δ bytes is bounded minus
extrema-first logical traffic. S denotes stress, L layered (native n
or mirrored m), and F focused controls.

| Pair | 127×73 E | B | Δ bytes | 320×180 E | B | Δ bytes | 720p E | B | Δ bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| S1 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S2 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S3 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S4 | 48110 | 48110 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S5 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S6 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S7 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S8 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S9 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S10 | 48109 | 48109 | 0 | 94054 | 94054 | 0 | 946054 | 946054 | 0 |
| S11 | 529082 | 463368 | -4343072 | 3569870 | 3066008 | -18527328 | 62073570 | 53923224 | -263165760 |
| S12 | 561093 | 464686 | -6371776 | 3587008 | 3063437 | -19252040 | 62073570 | 53923224 | -263165760 |
| S13 | 34536 | 34536 | 0 | 126402 | 126402 | 0 | 1830402 | 1830402 | 0 |
| S14 | 34536 | 34536 | 0 | 126402 | 126402 | 0 | 1830402 | 1830402 | 0 |
| S15 | 34536 | 34536 | 0 | 126402 | 126402 | 0 | 1830402 | 1830402 | 0 |
| S16 | 34536 | 34536 | 0 | 126402 | 126402 | 0 | 1830402 | 1830402 | 0 |
| L1n | 640127 | 413307 | -15029528 | 2816659 | 2816659 | 0 | 35528355 | 35528355 | 0 |
| L1m | 640566 | 413911 | -15020160 | 2802071 | 2802071 | 0 | 35556661 | 35556661 | 0 |
| L2n | 646774 | 412937 | -15495264 | 2753251 | 2753251 | 0 | 35188755 | 35188755 | 0 |
| L2m | 647801 | 412947 | -15564600 | 2742099 | 2742099 | 0 | 35217061 | 35217061 | 0 |
| L3n | 666168 | 411739 | -16865520 | 2606729 | 2606729 | 0 | 34424665 | 34424665 | 0 |
| L3m | 668087 | 412475 | -16944256 | 2593868 | 2593868 | 0 | 34509568 | 34509568 | 0 |
| L4n | 669133 | 412022 | -17045368 | 2442229 | 2442229 | 0 | 33844521 | 33844521 | 0 |
| L4m | 670662 | 413094 | -17076344 | 2437938 | 2437938 | 0 | 33872823 | 33872823 | 0 |
| L5n | 131293 | 131293 | 0 | 661503 | 661503 | 0 | 10171772 | 10171772 | 0 |
| L5m | 131722 | 131722 | 0 | 639236 | 639236 | 0 | 10044403 | 10044403 | 0 |
| L6n | 203341 | 203341 | 0 | 705145 | 705145 | 0 | 10171766 | 10171766 | 0 |
| L6m | 203139 | 203139 | 0 | 670051 | 670051 | 0 | 10058565 | 10058565 | 0 |
| L7n | 668917 | 427006 | -16039792 | 3048888 | 3048888 | 0 | 39646000 | 39646000 | 0 |
| L7m | 668881 | 426041 | -16102224 | 3045455 | 3045455 | 0 | 39603550 | 39603550 | 0 |
| L8n | 670485 | 427483 | -16111496 | 2986338 | 2986338 | 0 | 39391309 | 39391309 | 0 |
| L8m | 668977 | 425682 | -16133136 | 2989763 | 2989763 | 0 | 39334708 | 39334708 | 0 |
| L9n | 675403 | 430123 | -16266152 | 2830392 | 2830392 | 0 | 38556463 | 38556463 | 0 |
| L9m | 675352 | 429656 | -16295816 | 2823537 | 2823537 | 0 | 38528165 | 38528165 | 0 |
| L10n | 668326 | 428357 | -15912240 | 2667614 | 2667614 | 0 | 37948009 | 37948009 | 0 |
| L10m | 669724 | 428355 | -16006096 | 2659038 | 2659038 | 0 | 37976318 | 37976318 | 0 |
| L11n | 143744 | 143744 | 0 | 676063 | 676063 | 0 | 10638726 | 10638726 | 0 |
| L11m | 144158 | 144158 | 0 | 668352 | 668352 | 0 | 10596256 | 10596256 | 0 |
| L12n | 203078 | 203078 | 0 | 729134 | 729134 | 0 | 10681174 | 10681174 | 0 |
| L12m | 202226 | 202226 | 0 | 712869 | 712869 | 0 | 10624568 | 10624568 | 0 |
| F1 | 45809 | 45809 | 0 | 91746 | 91746 | 0 | 943746 | 943746 | 0 |
| F2 | 45809 | 45809 | 0 | 91746 | 91746 | 0 | 943746 | 943746 | 0 |
| F3 | 45809 | 45809 | 0 | 91746 | 91746 | 0 | 943746 | 943746 | 0 |
| F4 | 45809 | 45809 | 0 | 91746 | 91746 | 0 | 943746 | 943746 | 0 |
| F5 | 34536 | 34536 | 0 | 126402 | 126402 | 0 | 1830402 | 1830402 | 0 |
| F6 | 163939 | 163939 | 0 | 862373 | 862373 | 0 | 15561763 | 15561763 | 0 |
