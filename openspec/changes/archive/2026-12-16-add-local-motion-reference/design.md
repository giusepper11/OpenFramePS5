# Design

## Context

The current C99 lab searches one half-displacement for a 64×48 pair.
On the three HUD targets its full-frame MAE is 2.5552 while reticle MAE
is 62.7121. Counting nonblack pixels in the protocol 1 absolute error maps
also exposes errors just outside the reticle. These are synthetic host
observations from the original `motion` method.

| HUD target | Reticle changed / 44 | Ring changed / 112 | Ring SAE | Full SAE |
| --- | ---: | ---: | ---: | ---: |
| 1 | 28 | 48 | 10412 | 25484 |
| 3 | 28 | 48 | 9644 | 25544 |
| 5 | 28 | 48 | 7852 | 19618 |

The ring is the two-pixel square dilation of the reticle minus the
reticle itself. Copying only unchanged endpoint pixels would leave all
48 damaged ring pixels on each target because none has identical endpoints.
See the [evaluation requirements](specs/interpolation-evaluation/spec.md).

## Goals / Non-Goals

Make a small integer reference that can be inspected one pixel at a time.
Test whether it distinguishes motion within a frame, preserves static
detail and accounts for uncertain evidence. Keep the original controls
and cut policy. Exclude automatic scene detection, a production HUD
classifier, subpixel search, learned models, GPU work and SDK changes.

## Decisions

### Keep the comparison optional

Use `openframe_quality_lab [--protocol 1|2] [--dump DIR]`. Accept either
option order once each. Keep no-argument and dump-only behavior identical
to protocol 1. Record SHA-256 over the original CSV bytes with LF endings,
including the final LF, as
`0d89cd5086fdc5381a6237713ef6ac20061a9a290f1a669a7bf1d00488f8476b`.
A second digest over all 153 PPMs in ascending ASCII filename order,
feeding each basename, LF and then its complete binary content, is
`de3975a2d4c28d358b641aceef9ffcdd82f253858f45c65e5ab2c3aff4d7b81d`.
Keep those checks independent of any previous build directory.

Use version 2 and origin `synthetic-host` with the existing columns followed
by `stationary,matched,a_only,b_only,fallback`. Populate these counts only
on local full rows. Leave all five empty elsewhere, including on the reset.
Within each scene, iterate targets 1, 3, 5 and methods repeat, blend,
motion, local. Always emit full and interior first. Append extra regions
in the order below. Reuse protocol 1 pixel and timing rules. Keep unknown
options, failed writes, unexpected planner paths and invalid views fatal.

### Limit input and lifetime

Keep the synchronous predictor under `tests/quality/`. The runner owns
fixed-capacity RGB8 storage, an output image, a byte per decision and a
reusable block field. Pass two const views, a distinct writable view and
caller-owned workspace. No per-pair heap allocation or retained state.
Keep masks, fixture code, scene labels and scoring in the runner or scorer.
The existing three methods stay independent of local scratch and decisions.

Require the protocol extent, RGB8, non-null storage, at least 192 bytes per
row, and a span covering the last row. Check the span using subtraction
and division before computing offsets. Reject overlapping writable buffers,
short workspace and intervals shorter than two microseconds before writes.
Preserve padding. The runner alone owns planner calls and skips all methods
on reset. Write the integer planner midpoint, even on target 3.

### Estimate motion on the midpoint grid

Considered independent forward and reverse fields, which allow a consistency
check but also need collision, hole and disagreement policies. Start with a
symmetric midpoint search to keep coverage and sign conventions explicit.
[FFmpeg](https://ffmpeg.org/ffmpeg-filters.html#minterpolate) documents
both search directions. [Park et al.](https://openaccess.thecvf.com/content/ICCV2021/papers/Park_Asymmetric_Bilateral_Motion_Estimation_for_Video_Frame_Interpolation_ICCV_2021_paper.pdf)
discuss asymmetric refinement and [Jeong et al.](https://openaccess.thecvf.com/content/CVPR2024/papers/Jeong_OCAI_Improving_Optical_Flow_Estimation_by_Occlusion_and_Consistency_Aware_CVPR_2024_paper.pdf)
discuss visibility ambiguities. Use these as comparisons. The prototype
imports no upstream code or weights.

1. Partition the target into 8×8 blocks. Search integer d in [−4,4]²
   using only each block's intersection with the four-pixel interior so
   all 81 candidates see identical support. Compare A(p−d) to B(p+d).
   Prefer the most exact RGB matches, then lowest summed absolute RGB
   difference, shortest squared displacement, ascending dy and dx.
   Mark a block supported if at least half its tested pixels match exactly.
2. If A(p) equals B(p) in all channels, return it as stationary. Otherwise
   try supported nonzero vectors from the current block and its eight
   neighbors. Prefer a pair of valid identical warped colors. Break ties
   by current block first, then neighboring blocks in row-major order.
3. A warped source outside the image or landing on an unchanged screen
   pixel cannot support moving content. If there is no matched pair, use
   the first candidate with exactly one usable source and copy that color.
   Never read outside the image. If both usable samples disagree, try the
   remaining candidates. With no supported choice, repeat A(p) as fallback.
   Test constant but different endpoint colors to force this path.
4. Encode the chosen class in a P6 map using white for stationary, green
   for matched, red for A-only, blue for B-only and magenta for fallback.
   Count the final choice once per pixel. A class describes evidence used
   by the predictor. The independently derived visibility mask below
   describes what the synthetic renderer knows.

This strict equality policy deliberately targets integer, noiseless fixtures.
Keep the decision rules independent of reticle coordinates and colors.
Generalizing to camera noise or fractional motion needs a later comparison.

### Add opposing motion and partial visibility

Use the existing base texture T(u,v) with channels (17u,29v,7u+13v) modulo
256. All rectangles below use half-open bounds. Let i be the reference
index, x increase rightward and y downward. Generate all seven frames by
absolute index. Keep the original six scenes and the marked cut unchanged.

| Scene | Rendering | Extra scoring regions in order |
| --- | --- | --- |
| hud | Existing horizontal pan and reticle | `hud` (44 pixels), `ring` (112) |
| split | T(x+64−2i,y+64) above y=24 and T(x+64+2i,y+64) from y=24 down | `upper`, `lower` inside the four-pixel margin, 1120 pixels each |
| occluder | Background T(x+64+2i,y+64). Draw a 16×16 rectangle with left L=12+2i and top 16, colored 255−T(x−L+64,y+64) per channel | `foreground`, `visible_a`, `visible_b` at the withheld instant |

For the occluder use y in [16,32). At the midpoint the foreground spans
[L,L+16). The background travels left by two pixels per step while the
rectangle moves right by two. Project the midpoint background into A at
x+2 and B at x−2. The strip [L+16,L+20) is visible only in A and
[L−4,L) only in B. Each covers 64 pixels. Verify with independent endpoint
coverage checks. Score the true regions for every method even when a
prediction falls back. Do not require exact recovery of hidden content.

### Reconcile output totals

Eight scenes yield 24 pairs including one marked reset, hence 92
predictions. Expect 184 ordinary region rows, 24 additional HUD and ring
rows, 24 split rows, 36 occluder rows and one reset, totaling 269 data
rows. Prefix protocol 2 filenames with `v2_`. Each scored target exports
A, B, reference, four predictions, four absolute error maps and one
`local_decision` map, totaling 276 PPM files. Do not export a skipped pair.
Pool errors by sample count within a single region and compare the original
six scenes separately from the expanded corpus.

## Risks / Trade-offs

- Equal endpoint colors may conceal transient motion. Include a repeated
  pattern with identical endpoints and a different midpoint. Report this
  failure explicitly and never use the held-out answer to break a tie.
- The search can reject valid occluded content. Compare the visibility
  strips, decision coverage and worst boundary crops alongside aggregate
  scores. Keep fallback pixels in all applicable denominators.
- A fixed motion bound favors the controls. Exercise an out-of-range pair
  as a diagnostic without claiming general 30 FPS quality or timing.

## Migration Plan

Add the private method and protocol behind the explicit selection. Keep
the SDK install and default invocation stable. Roll back by removing only
the opt-in path, its private tests and related documentation. No persisted
SDK state needs migration.
