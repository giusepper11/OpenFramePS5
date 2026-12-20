# interpolation-evaluation Specification

## Purpose

Compare color-only midpoint predictions against withheld synthetic images
under repeatable host conditions, with explicit accounting for resets.

## Requirements

### Requirement: Withhold intermediate images

The laboratory SHALL generate seven 64×48 RGB8 frames per scene at nominal
60 Hz, indexed 0 through 6. Each method SHALL receive only successive even
endpoints, their dimensions and timing. Only the protocol 5 hybrid may retain
motion evidence from the preceding pair. The scorer SHALL compare predictions
directly with the intervening odd frame by index without spatial alignment.
Reference pixels, masks, scene motion and prior predictions SHALL remain
unavailable to the methods.

#### Scenario: A complete uninterrupted sequence

- **WHEN** a scene has no reset between endpoints
- **THEN** pairs (0,2), (2,4) and (4,6) are scored against 1, 3 and 5 respectively

#### Scenario: Microsecond rounding

- **WHEN** endpoints 2 and 4 have timestamps 33333 and 66666 microseconds
- **THEN** the source candidate at 49999 microseconds is scored against index 3 at 50000 microseconds

#### Scenario: Withheld answer changes

- **WHEN** only the withheld image changes from an exact match to a different image
- **THEN** the predictions remain identical and the measured error changes

### Requirement: Account for cuts and startup

The laboratory SHALL exercise real-frame startup and explicit reset through
the planner. It SHALL skip synthesis across a marked cut, record that pair
once with the reset reason and exclude it from all quality denominators.
The next valid pair SHALL start with the new real endpoint.

#### Scenario: Cut before frame 3

- **WHEN** the cut sequence changes scene at index 3
- **THEN** startup at 0 uses the real frame, pair (2,4) resets to real frame 4 without a score, and pairs (0,2) and (4,6) are scored normally

### Requirement: Compare three fixed baselines

For every eligible pair the laboratory SHALL evaluate previous-frame
repetition, equal per-channel blending rounded down and a global
motion-compensated midpoint estimated from the endpoints. Equal motion
costs SHALL prefer zero motion when it is among the best candidates.

#### Scenario: Unchanging scene

- **WHEN** the reference and both endpoints are identical
- **THEN** all three predictions are byte-exact and motion is zero

#### Scenario: Fractional mean

- **WHEN** a channel changes from 0 to 255
- **THEN** repetition returns 0 and blending returns 127

#### Scenario: Known translations

- **WHEN** the horizontal, vertical and diagonal texture controls move by (2,0), (0,2) and (2,2) pixels per reference step respectively
- **THEN** motion compensation exactly recovers each midpoint inside the four-pixel margin and both simpler baselines have nonzero error there

### Requirement: Quantify errors by region

For each prediction the laboratory SHALL report RGB channel sample count,
sum of absolute differences, sum of squared differences and maximum absolute
difference over the full frame and the interior excluding four border pixels
on every side. The HUD scene SHALL also score the fixed overlay separately.
All scores SHALL use raw channel values with no resampling.

#### Scenario: One damaged HUD channel

- **WHEN** a prediction differs from the reference by 3 in one covered HUD channel only
- **THEN** full-frame and HUD records each have absolute sum 3, squared sum 9 and maximum 3, with 9216 full-frame channel samples

#### Scenario: Invalid scoring inputs

- **WHEN** the scorer receives mismatched dimensions or an empty or out-of-bounds region
- **THEN** it reports failure without emitting a score for that input

### Requirement: Produce reproducible host reports

The host tool SHALL emit deterministic CSV labeled synthetic with a protocol
version, scene, endpoint and target indices, source times, outcome, method,
region and integer metrics. It SHALL support optional lossless image export
without changing the scores. It SHALL exit nonzero with a diagnostic on
invalid arguments, failed checks or output errors.

#### Scenario: Complete default run

- **WHEN** the static, horizontal, vertical, diagonal, HUD and cut scenes run twice
- **THEN** both reports are identical with 17 scored pairs, 51 predictions and one skipped pair in each report

#### Scenario: Visual inspection

- **WHEN** image export is requested in a writable output directory
- **THEN** each scored pair has both endpoints, the reference, each prediction and its absolute difference image, and the CSV matches a run without export

#### Scenario: Bad invocation

- **WHEN** an unknown option is supplied or the requested export directory is unwritable
- **THEN** the run returns failure and identifies the error on standard error

### Requirement: Select a compatible comparison protocol

The laboratory SHALL retain protocol 1 by default, including its existing
CSV and image names and bytes. With `--protocol 2` it SHALL compare
`local` alongside `repeat`, `blend` and `motion` on the six original
scenes followed by `split` and `occluder`. Protocol 2 SHALL identify
itself in every row and use distinct export names.

#### Scenario: Existing automation

- **WHEN** the executable is run with no arguments or only a valid dump option
- **THEN** its normalized CSV still has 112 data rows and a requested export still has the same 153 images

#### Scenario: Opt-in comparison

- **WHEN** protocol 2 runs twice on the host
- **THEN** both reports match with 23 eligible pairs, 92 predictions and one unscored reset at cut target 3
- **AND** the original three methods yield the same pixels and common region scores as protocol 1 on the original pairs

#### Scenario: Invalid selection

- **WHEN** a protocol value is absent, unsupported or specified twice
- **THEN** the command fails with a diagnostic before emitting a report or writing images

### Requirement: Estimate a local midpoint from color alone

The local reference SHALL reconstruct the midpoint deterministically from
the two real RGB8 inputs and timing alone. It SHALL leave inputs untouched
and reject invalid image layouts, invalid times or insufficient workspace
before changing output. Predictions and decisions SHALL be independent of
scene identity, evaluation masks, reference pixels and call history.

#### Scenario: Endpoint isolation

- **WHEN** an identical pair is evaluated after unrelated pairs with the reference and scoring masks changed
- **THEN** the local prediction and pixel decisions match the first evaluation byte for byte

#### Scenario: Invalid storage or timing

- **WHEN** the pair has incompatible extents, an unsupported format, a short stride or buffer, insufficient workspace or no representable midpoint
- **THEN** the local reference returns failure and leaves the prediction and decisions unchanged

#### Scenario: Exact controls

- **WHEN** the local method predicts each static, horizontal, vertical and diagonal target
- **THEN** every static pixel and every translation pixel inside the four-pixel margin matches the withheld image exactly

### Requirement: Preserve stationary detail and measure nearby damage

Protocol 2 SHALL score the fixed reticle and the two-pixel neighborhood
around it separately for every method. The neighborhood SHALL contain all
non-reticle pixels within Chebyshev distance two of the reticle. The local
method SHALL preserve identical endpoint colors at their original locations.

#### Scenario: Reticle against a moving background

- **WHEN** the three HUD targets are evaluated
- **THEN** the local method has zero error on all 44 reticle pixels per target
- **AND** on each target the local method has lower absolute error sum than global motion in both the 112-pixel neighborhood and the full frame

#### Scenario: Stationary detail away from the center

- **WHEN** a nonwhite stationary pattern is placed off center over translating content in a control pair
- **THEN** the local method preserves every unchanged pattern pixel without receiving its location

### Requirement: Evaluate independent motion and partial visibility

The laboratory SHALL measure both halves of the split scene independently
inside the four-pixel margin. In the occluder scene it SHALL score the
midpoint foreground and two disjoint background strips visible in only
one endpoint. Every method SHALL include these pixels in full-frame
metrics regardless of its decisions.

#### Scenario: Opposite translations

- **WHEN** the upper and lower textures move in opposite horizontal directions
- **THEN** each local prediction has zero squared error in both interior halves while the global method has nonzero squared error in at least one half

#### Scenario: Moving opaque rectangle

- **WHEN** the foreground moves across the background
- **THEN** each method reports separate errors for 256 foreground pixels, 64 A-only background pixels and 64 B-only background pixels on every target

### Requirement: Account for every local sampling decision

For every local prediction the laboratory SHALL distinguish stationary,
matched, A-only, B-only and fallback decisions. Each output pixel SHALL
contribute to exactly one count. A pixel with no supported estimate SHALL
repeat the unwarped previous pixel and remain scored. The optional export
SHALL include a lossless decision map for every local prediction.

#### Scenario: Unsupported change

- **WHEN** every pixel changes from solid black to solid white
- **THEN** all 3072 pixels repeat black as fallback and none are reported as a match

#### Scenario: Auditable export

- **WHEN** protocol 2 runs with and without image export
- **THEN** the reports are identical and each exported decision map reproduces its five full-frame counts totaling 3072
- **AND** no decision map, prediction or score is generated across the marked cut

### Requirement: Compare adaptive visibility on identical inputs

Protocol 3 SHALL add an `adaptive` midpoint to the four protocol 2 methods
on the same eight scenes, targets and regions. Earlier protocols SHALL
retain their outputs and the default SHALL remain protocol 1.

#### Scenario: Paired evaluation

- **WHEN** the lab runs with `--protocol 3`
- **THEN** it reports 115 predictions on 23 pairs, 335 scored rows and one unscored reset at cut target 3
- **AND** the four baseline reports agree with protocol 2 apart from the version

#### Scenario: Unsupported protocol

- **WHEN** a protocol is missing its value, repeated or unsupported
- **THEN** the lab fails with a diagnostic before emitting CSV or images

### Requirement: Select visible samples at moving boundaries

The adaptive method SHALL use only the two color inputs, geometry and
timing. It SHALL preserve all non-fallback local pixels and decisions.
For unsupported pixels it SHALL select a motion-compensated sample from
A or B only with unambiguous visibility evidence. Unresolved pixels SHALL
retain the original fallback and remain in all applicable scores.

#### Scenario: Occlusion and disocclusion

- **WHEN** each occluder midpoint is reconstructed
- **THEN** adaptive reconstruction selects A on the 64 visible_a pixels and B on the 64 visible_b pixels and reduces absolute error in each strip relative to local
- **AND** the foreground remains exact and full-frame squared error falls

#### Scenario: Reverse playback

- **WHEN** the occluder endpoint images exchange places with increasing timestamps
- **THEN** the same background strips exchange source labels and retain their reconstructed colors

#### Scenario: Missing evidence

- **WHEN** both endpoints are uniform and change from black to white
- **THEN** all 3072 adaptive pixels repeat A as fallback

#### Scenario: Independence and invalid calls

- **WHEN** unrelated calls precede an identical input pair
- **THEN** the adaptive output and decisions remain identical and the input bytes are unchanged
- **AND** invalid input dimensions or non-increasing times cause failure without changing output or decisions

### Requirement: Audit both visibility decisions

Protocol 3 SHALL export lossless images under a distinct `v3_` prefix
and report independent stationary, matched, A-only, B-only and fallback
counts on the local and adaptive full-frame rows.

#### Scenario: Inspect paired maps

- **WHEN** export is enabled
- **THEN** the 345 images include both decision maps, all predictions and absolute RGB errors on every scored pair with no images for the reset
- **AND** each map reproduces the five counts totaling 3072 and the CSV matches a run without export

#### Scenario: Unwritable destination

- **WHEN** the lab cannot write a requested image
- **THEN** it exits with failure and identifies the export error

### Requirement: Exercise synthetic stress scenes

Protocol 4 SHALL add subpixel, repeated, low_contrast, noise, lighting,
transparency, crossing and parallax to the eight protocol 3 scenes. Each
SHALL have seven deterministic images and three withheld midpoints.
Earlier protocols SHALL retain their reports and exports unchanged.

#### Scenario: Fractional movement

- **WHEN** the subpixel sequence advances by one frame
- **THEN** the texture moves by (1.5, -0.5) pixels with bilinear color at half positions and integer positions at even indices

#### Scenario: Ambiguous translation

- **WHEN** the alternating columns move by one pixel per frame
- **THEN** both even endpoints are identical and the withheld image differs everywhere

#### Scenario: Paired run

- **WHEN** the lab runs with `--protocol 4`
- **THEN** all six methods score the same 47 pairs with 282 predictions, 690 scored rows and one unscored reset at cut target 3
- **AND** common scores and image bytes match protocol 3 on its eight scenes

### Requirement: Reconstruct uncertain motion at half-pixel precision

The `robust` predictor SHALL estimate confidence from endpoint color alone,
retain supported adaptive pixels and reconsider fallback using bilinear
sampling or blending. It SHALL keep unsupported border pixels in the
scores. Decisions SHALL be deterministic and independent of the reference,
scene, masks and call history.

#### Scenario: Fractional control

- **WHEN** each clean subpixel pair is evaluated
- **THEN** robust reconstruction reduces interior absolute error relative to adaptive and uses bilinear samples

#### Scenario: Repetition

- **WHEN** a repeated pattern has multiple equal motion matches
- **THEN** confidence is ambiguous even if the chosen output is stationary

#### Scenario: Low confidence

- **WHEN** every channel changes uniformly from 0 to 255
- **THEN** the robust method blends to 127 with no high confidence pixels

#### Scenario: Invalid input

- **WHEN** predictor dimensions or timing are invalid
- **THEN** it returns failure without modifying output or diagnostics

### Requirement: Export uncertainty alongside error

Protocol 4 SHALL add two decision classes for resampling and blending
and distinguish strong, weak and ambiguous block confidence. Its full
robust rows SHALL report both sets of pixel counts separately.

#### Scenario: Verify maps

- **WHEN** a protocol 4 report is exported with images
- **THEN** the CSV matches a run without export, and the 893 lossless images include 47 robust predictions with their error, decision and confidence maps
- **AND** each robust map reproduces its reported counts totaling 3072 pixels

#### Scenario: Failed invocation

- **WHEN** the protocol is unsupported or a requested image cannot be written
- **THEN** the tool returns failure with a diagnostic

### Requirement: Compare hybrid reconstruction on matched inputs

Protocol 5 SHALL run the six existing methods and hybrid on the 47 protocol
4 pairs plus three cue-loss pairs. It SHALL preserve earlier protocols,
common image bytes and scores, and keep protocol 1 as the default.

#### Scenario: Complete report

- **WHEN** the lab runs with `--protocol 5`
- **THEN** it emits 350 predictions, 847 scored rows and one unscored cut reset
- **AND** identical CSV with and without export and 1200 images with export

#### Scenario: Invalid invocation

- **WHEN** the protocol option is invalid or an export fails
- **THEN** the command fails with a diagnostic

### Requirement: Recover uncertain pixels and revalidate occlusions

Hybrid SHALL use global and local confidence, compensate additive brightness
changes and distinguish bilateral and unilateral bilinear sampling. It SHALL
recheck one-sided decisions for conflicting motion evidence and retain the
existing choice where revalidation is inconclusive.

#### Scenario: Fractional border

- **WHEN** hybrid processes a clean subpixel pair
- **THEN** 2760 bilateral pixels and 308 pixels with one valid footprint are exact and four unsupported pixels retain fallback

#### Scenario: Brightness ramp

- **WHEN** the lighting sequence is scored
- **THEN** hybrid reduces full-frame absolute error relative to both robust and global motion

#### Scenario: Crossing objects

- **WHEN** crossing and occluder are scored
- **THEN** revalidation reduces crossing absolute error relative to robust and occluder remains exact

#### Scenario: Invalid pair

- **WHEN** dimensions or timestamps are invalid
- **THEN** the call fails without modifying prediction, diagnostics or history

### Requirement: Limit temporal evidence

Hybrid SHALL use a reliable preceding displacement only to resolve compatible
ties on a contiguous pair. It SHALL discard evidence across scene changes,
cuts and timing gaps and never propagate a tie as new evidence.

#### Scenario: Missing cue

- **WHEN** a moving cue leaves the search area and the prior motion ties for best
- **THEN** the next ambiguous midpoint uses history and improves over a cold start
- **AND** another ambiguous pair cannot reuse that evidence

#### Scenario: Unobservable motion

- **WHEN** all repeated endpoints are identical without a prior cue
- **THEN** no pixel uses history and all errors remain in the scores

### Requirement: Audit hybrid choices

Protocol 5 SHALL report disjoint counts for sampling decisions, local
confidence and recovery sources on hybrid full rows and export their maps.

#### Scenario: Inspect diagnostics

- **WHEN** the three hybrid maps are decoded for each scored pair
- **THEN** each reproduces its own counts totaling 3072 pixels including border, revalidation and history choices in the source map

### Requirement: Run offscreen Vulkan parity checks

The host laboratory SHALL expose a separate, opt-in Vulkan parity test. Its
default build and installed SDK SHALL remain usable without Vulkan. An
enabled run SHALL identify the Vulkan device and report the synthetic cases
and comparison counts. Failure to obtain a usable device or complete Vulkan
execution SHALL fail the test with a diagnostic.

#### Scenario: Protocol 5 endpoints

- **WHEN** the test runs with a usable Vulkan device
- **THEN** it dispatches each kernel on the 50 eligible synthetic 64×48 endpoint pairs from protocol 5 and reports whether each result matches its CPU reference byte for byte
- **AND** it omits the pair across the marked scene cut

#### Scenario: Device execution is unavailable

- **WHEN** the Vulkan test is enabled and no compatible compute device is available
- **THEN** the test fails with a device diagnostic and reports no parity result

#### Scenario: A result diverges

- **WHEN** a kernel result differs from the CPU expectation
- **THEN** the test fails and identifies the first kernel, case, pixel coordinate and differing channel, footprint mask or padding word with expected and actual values

### Requirement: Match packed RGB8 copy and blend

The copy kernel SHALL reproduce the previous endpoint. The blend kernel
SHALL average corresponding RGB channels independently and round down.
Both SHALL clear the upper byte of each active packed RGB8 result word.

#### Scenario: Odd per-channel sum

- **WHEN** the previous pixel is (0, 255, 17) and the current pixel is (255, 254, 22)
- **THEN** copy returns (0, 255, 17) and blend returns (127, 254, 19)

### Requirement: Match half-pixel reconstruction with supplied displacement

The reconstruction test SHALL accept a supplied signed displacement D in
half-pixel sampling coordinates. At position p it SHALL sample A and B at
2p−D and 2p+D respectively, use the CPU reference rounding, and report
which footprints are complete. It SHALL average two valid samples rounded
down, use the single valid sample when available, and copy unwarped A
when neither is valid.

#### Scenario: Integer and fractional footprints

- **WHEN** the test exercises zero displacement and signed odd displacements with integer, one-axis fractional and two-axis fractional samples
- **THEN** each valid channel is computed as `floor((sum of four taps + 2) / 4)`, with taps duplicated on integer axes
- **AND** reversing the endpoints and negating the displacement preserves results where both footprints are valid and exchanges the footprint bits where only one is valid

#### Scenario: Border support

- **WHEN** a footprint reaches the last integer texel or extends half a pixel outside the image
- **THEN** the integer footprint is valid and the out-of-bounds footprint is invalid
- **AND** the result and the footprint mask agree with the CPU expectation at edges and corners, including where neither footprint is complete

### Requirement: Preserve padding and reject invalid layouts

The parity test SHALL compare active pixels and verify that the dispatch
leaves row padding and trailing guards intact. It SHALL reject invalid
extents, strides or backing ranges before dispatch.

#### Scenario: Padded dimensions and partial workgroups

- **WHEN** all three kernels run on the synthetic 127×73 control with distinct padded strides for the two inputs and output
- **THEN** every active output matches its CPU expectation and every padding and guard word retains its sentinel value

#### Scenario: Short stride or buffer

- **WHEN** the proposed row stride is shorter than the active row or the supplied buffer range is too small
- **THEN** the test harness rejects the dispatch and the output sentinel remains intact

### Requirement: Match Hybrid local block motion in Vulkan

The offscreen Vulkan motion test SHALL estimate motion for every 8×8 block
of a synthetic 64×48 RGB8 pair. Each block SHALL match the Hybrid CPU
reference's signed A-to-B displacement, best and runner-up RGB absolute
costs, cost gap, count of best-cost candidates, and strong, weak, or
ambiguous confidence. The search SHALL use only the two real endpoints
and their layouts.

#### Scenario: Signed shifts and common support

- **WHEN** signed translations with odd components are scored, including in edge and corner blocks
- **THEN** all 48 block records match the CPU exactly, using the same support for every candidate within each block and mathematical floor for negative half shifts

#### Scenario: All block candidates tied

- **WHEN** all 289 candidates tie on a block of a uniform pair
- **THEN** the block reports the first displacement `(-8, -8)` in ascending `dy`, then `dx` order, a runner-up equal to the best cost, 289 best-cost candidates, and ambiguous confidence

#### Scenario: Block confidence thresholds

- **WHEN** synthetic controls exercise the CPU gap and residual thresholds
- **THEN** a gap below two per channel sample is ambiguous, a qualifying gap with cost at most six per channel sample is strong, and a qualifying gap above that cost is weak

### Requirement: Match Hybrid compensated global displacement in Vulkan

The offscreen Vulkan motion test SHALL match the Hybrid CPU reference's
signed exposure and integer compensated cost for each of 289 global
displacements. Its global summary SHALL match the CPU's winner, runner-up
cost, gap, count of best-cost candidates and reliability flag. The scores
SHALL use the two endpoints on the common four-pixel interior.

#### Scenario: Exposure and residual

- **WHEN** a candidate has distinct middle values in its signed B-minus-A channel differences
- **THEN** its exposure is the lower median and its cost is the sum of absolute deviations from that median

#### Scenario: Signed exposure on lighting pairs

- **WHEN** the lighting pairs and a reversed lighting pair are scored
- **THEN** each candidate's signed exposure and cost match the CPU reference

#### Scenario: Tied global minimum

- **WHEN** several candidates have the same minimum cost
- **THEN** the first in ascending `dy`, then `dx` order wins, every tied candidate is counted, and the equal-cost runner-up gives zero gap and false reliability

#### Scenario: Unique exact global match

- **WHEN** a unique zero-cost candidate has a positive gap below two per channel sample
- **THEN** the result is reliable, as in the Hybrid CPU reference

### Requirement: Compare Vulkan motion on identical synthetic pairs

The opt-in Vulkan motion test SHALL compare integer fields exactly against
the Hybrid CPU estimators on the same 50 eligible synthetic protocol 5
pairs, omitting the marked cut and reporting separate counts for focused
controls. The estimates SHALL be independent of prior pairs and outputs.

#### Scenario: Protocol 5 and repeated submissions

- **WHEN** both estimators receive the same endpoint bytes for each eligible protocol 5 pair and a pair is repeated after an unrelated submission
- **THEN** the test compares 48 block records, 289 global candidates and one global summary per eligible pair, reports one skipped cut, and confirms identical motion records on the repeated submission

#### Scenario: Padded input

- **WHEN** a 64×48 motion control uses distinct valid endpoint strides and output guards
- **THEN** its active records match the tightly packed CPU reference and all output guard words retain their sentinels

#### Scenario: Invalid motion layout

- **WHEN** the extent is unsupported, a stride is short, or a declared input or output range is insufficient
- **THEN** the test rejects the input before dispatch and leaves output sentinels intact

### Requirement: Validate Vulkan motion synchronization on both host devices

The motion test SHALL run with Khronos synchronization validation enabled
on Mesa Lavapipe and an NVIDIA GeForce RTX 3080. Each run SHALL identify the
device, driver, validation status, and synthetic comparison counts. Device
or validation setup failure, execution failure, a validation error, or a
parity mismatch SHALL fail the test with a diagnostic.

#### Scenario: Validated motion chain

- **WHEN** the full motion suite runs on each required device with synchronization validation enabled
- **THEN** the upload, estimation, reduction, and readback complete with zero validation errors and exact CPU parity

#### Scenario: Injected motion mismatch

- **WHEN** a CPU-expected motion field is deliberately changed
- **THEN** the motion runner exits nonzero and identifies the first differing pass, pair, block coordinate or candidate displacement where applicable, field, and expected and actual values

### Requirement: Compare motion search scales on paired inputs

The host comparison SHALL evaluate full, half and hierarchical search on
the same 50 eligible protocol 5 pairs. Each SHALL predict a 64×48 RGB8
midpoint from only the two real endpoints and timing, with identical
reconstruction and fallback rules. The comparison SHALL preserve existing
lab protocols, defaults and outputs.

#### Scenario: Matched run and cut

- **WHEN** the synthetic sequence runs in protocol order
- **THEN** the report contains 150 predictions, 363 scored region rows and one unscored reset at cut target 3
- **AND** the next pair (4,6) matches a cold start for each variant

#### Scenario: No answer leakage

- **WHEN** only the withheld image, scoring masks or preceding pairs change
- **THEN** each prediction and its sampling decisions remain byte-identical

#### Scenario: Invalid inputs

- **WHEN** an endpoint has an unsupported extent or the timestamps lack a representable midpoint
- **THEN** the comparison rejects that pair before changing predictions or diagnostics

### Requirement: Isolate the contribution of refinement

Half search SHALL use a 32×24 field of input pixels and express its
displacements in original pixel units by doubling each component.
Hierarchical search SHALL use the same seeds and evaluate nine shifts
centered on each seed per 8×8 output block. Full search SHALL estimate
motion directly on the original inputs. All variants SHALL retain
unsupported pixels in the scores.

#### Scenario: Odd displacement

- **WHEN** a control block has a unique best shift (3,−1) around a doubled seed (2,−2)
- **THEN** half retains (2,−2), hierarchical selects (3,−1) and both produce original-size outputs

#### Scenario: Exact controls

- **WHEN** static and unambiguous even horizontal, vertical and diagonal translation controls run
- **THEN** every method reproduces all static pixels and all translation pixels inside the four-pixel margin exactly

#### Scenario: No usable motion

- **WHEN** a changed pixel has no supported motion or neither warped footprint is complete
- **THEN** all variants use the same unwarped fallback and count the pixel in the fallback total

### Requirement: Inspect visual gains and regressions

The comparison SHALL emit deterministic synthetic CSV with per-pair,
per-method region scores and full-frame decision counts. Optional lossless
panels SHALL show the reference, predictions and per-channel absolute errors
at original scale. Export SHALL preserve scores and exclude reset pairs.

#### Scenario: Paired visual evidence

- **WHEN** two runs use the same inputs and only the second requests export
- **THEN** CSV matches exactly and the second produces 50 panels
- **AND** each prediction's error pixels reproduce its full-frame SAE, SSE and maximum error with all 3072 pixel decisions accounted for

#### Scenario: Sensitive regions

- **WHEN** HUD, split and occluder targets are scored
- **THEN** each variant reports the reticle and surrounding ring separately for HUD, both interior halves for split, and foreground plus both one-sided strips for occluder

#### Scenario: Invalid invocation or output failure

- **WHEN** an option is unknown, a requested export lacks a directory argument or an output cannot be written
- **THEN** the runner exits nonzero with a diagnostic

### Requirement: Reject unsupported border confidence

The candidate SHALL prevent a weak or ambiguous coarse match from
becoming a trusted local shift on insufficient common support. Changed
pixels without a trusted local estimate SHALL use the existing reliable
global recovery or repeat A when no usable estimate exists.

#### Scenario: False strong corners

- **WHEN** subpixel target 1 is reconstructed
- **THEN** neither lower corner block trusts the spurious (−12,8) local shift and full-frame RGB SAE is at most 384
- **AND** neither lower 8×8 corner has higher SAE than half search on that target

#### Scenario: Transparent overlay

- **WHEN** transparency target 1 is reconstructed
- **THEN** full-frame SAE is at most 26,128 and neither lower 8×8 corner exceeds its corresponding half-search SAE

#### Scenario: Insufficient evidence

- **WHEN** a changed pixel has no supported local or global estimate
- **THEN** its output equals unwarped A and it contributes to the fallback count

### Requirement: Preserve supported motion at occlusions

The candidate SHALL allow a strong coarse estimate to remain usable when
a unique refinement confirms its displacement on sufficient support but
weakens its confidence. Tied, unsupported or conflicting refinement SHALL
NOT inherit strong confidence solely from the coarse estimate.

#### Scenario: Mixed foreground and background

- **WHEN** occluder target 3 is evaluated on the original endpoints
- **THEN** the two blocks starting at (16,16) and (16,24) retain usable (+4,0) motion
- **AND** the 64 B-only pixels have total RGB SAE at most 5,192 and the full frame has SAE at most 48,858

#### Scenario: Disagreement or ambiguity

- **WHEN** the coarse estimate is strong but refinement ties, has no common support or selects another shift
- **THEN** no coarse confidence inheritance is recorded and any refined displacement must qualify independently

### Requirement: Audit the candidate against frozen controls

The opt-in host comparison SHALL report deterministic synthetic scores,
confidence decisions and global rescues for half, original hierarchical
and corrected hierarchical predictions on identical inputs. The original
three-method CSV and panels SHALL remain unchanged. Only the scorer may
use references, masks or scene identity.

#### Scenario: Complete paired run

- **WHEN** the comparison runs with and without visual export
- **THEN** both reports match with 150 predictions, 363 scored rows and one unscored cut reset
- **AND** export produces 50 lossless panels with reference, predictions and absolute errors, excluding the cut

#### Scenario: Protected regions and exact controls

- **WHEN** the candidate is assessed for advancement
- **THEN** advancement requires exact static pixels, exact even translation interiors, lower pooled full-frame SAE than half and no increase over half for any individual reticle, ring, A-only or B-only strip
- **AND** a regression in one protected region blocks advancement even if pooled error falls

#### Scenario: Invalid pair

- **WHEN** an unsupported extent or timing without a valid midpoint is supplied
- **THEN** estimation fails without altering predictions or diagnostics

#### Scenario: Export failure

- **WHEN** a valid comparison requests an unwritable export destination
- **THEN** the runner exits nonzero with a diagnostic

### Requirement: Evaluate motion confidence at native extents

The host lab SHALL compare half, original hierarchical and corrected
hierarchical predictions on identical synthetic endpoints at 127×73,
320×180 and explicitly selected 1280×720. It SHALL retain the 16-position
confidence policy, full-size global control and existing 64×48 outputs.
Only the scorer may use reference pixels, scene identity or layer masks.

#### Scenario: Partial blocks and odd dimensions

- **WHEN** the 127×73 controls run with padded rows
- **THEN** the 64×37 coarse images supply 40 coarse and 160 output blocks
- **AND** each method accounts for 9,271 active pixels without changing padding or guards

#### Scenario: Exact controls and absent support

- **WHEN** static and unambiguous in-range even translation controls run at each extent
- **THEN** all static pixels and all translation pixels on the common supported interior are exact
- **AND** a changed pixel with no usable local or global evidence repeats A and remains scored

#### Scenario: Invalid input

- **WHEN** an input has inconsistent dimensions, a short stride or range, an overflowing storage calculation or no representable midpoint
- **THEN** the lab fails with a diagnostic before modifying predictions or counters

### Requirement: Separate parallax gains from layer damage

For each parallax target and its horizontal mirror the lab SHALL report
foreground and background scores independently, with a matched run that
disables inheritance alone. It SHALL report block support, displacement,
confidence action and sampling decisions for affected regions.

#### Scenario: Existing right-edge regression

- **WHEN** the original 64×48 parallax pair (4,6) is scored against target 5
- **THEN** original and corrected background SAE are 110,980 and 126,706, while foreground SAE are 33,402 and 25,982
- **AND** the full-frame change is +8,306 and the report identifies the four inherited blocks in the last column

#### Scenario: Mirrored inputs

- **WHEN** both endpoints, the withheld target and scoring masks are horizontally reflected before evaluation
- **THEN** each method estimates motion again and foreground plus background sample counts and SAE equal the full-frame totals
- **AND** the mirrored 64×48 target 5 corrected full-frame SAE is 133,236

#### Scenario: Hidden layer regression

- **WHEN** pooled error falls but one background region worsens against original hierarchical search
- **THEN** the report identifies its orientation, extent, target and signed delta and flags it for review

### Requirement: Reproduce scaled comparison evidence

The comparison SHALL emit deterministic synthetic scores per extent,
orientation, target, method and region. Optional lossless crops SHALL
share coordinates across methods and show raw absolute error. Existing
reports and panels SHALL remain reproducible.

#### Scenario: Matched exports

- **WHEN** the same suite runs twice with export enabled only once
- **THEN** normalized scores match and every crop agrees with the corresponding source pixels and absolute differences

#### Scenario: Failed export

- **WHEN** an export cannot be written
- **THEN** the command fails with a diagnostic identifying the output
### Requirement: Attribute inheritance effects by block composition

The optional synthetic CPU diagnostic SHALL partition each parallax target by midpoint block composition and inheritance action. For each layer it SHALL report active pixel counts, RGB SAE for corrected and veto-only predictions, and signed corrected minus veto-only SAE. Only scoring may use the midpoint mask or reference. Both predictions SHALL share full-size global scoring and differ in policy only by inheritance.

#### Scenario: Mixed and single-layer blocks

- **WHEN** the native and mirrored scaled parallax cases run at 127×73, 320×180 and separately selected 1280×720
- **THEN** each clipped 8×8 output block belongs to exactly one class of foreground only, background only or mixed according to its active pixels
- **AND** each target's partitions reconcile with its independent layer and frame totals, including unchanged pixels and empty classes
- **AND** gains and losses are reported separately before summing signed changes

#### Scenario: Trace a paired crop

- **WHEN** the diagnostic identifies the worst background block for each existing scaled crop
- **THEN** its extent, orientation, target, block and crop origins match the existing corrected versus original selection
- **AND** the report links support, displacement and confidence action to per-layer counts and signed error changes for each veto-only to corrected sampling transition, including stationary, local, global and fallback outcomes

#### Scenario: Original parallax control

- **WHEN** the diagnostic scores the native 64×48 pair (4,6) against target 5
- **THEN** it accounts for all four inherited rightmost blocks and reports the +8,306 full-frame SAE change against original separately from the veto-only comparison

#### Scenario: Invalid invocation

- **WHEN** the diagnostic is requested with an unknown option
- **THEN** the runner exits nonzero with a diagnostic and emits no scores

### Requirement: Measure the effect of sharing coarse motion on background error

The optional synthetic CPU report SHALL compare shared coarse motion with a replay restricted to each output block's own coarse samples. Both runs SHALL use identical endpoints, coarse candidate displacements, refinement and confidence rules, full-size global scoring and reconstruction. Only scoring may use scene labels, layer masks or withheld reference pixels.

#### Scenario: Shared evidence and endpoint coverage

- **WHEN** a full or clipped 16×16 group is inspected
- **THEN** its active 8×8 output blocks account for all common coarse positions exactly once and their RGB absolute difference sums reproduce every shared candidate cost
- **AND** the trace identifies group and block origins, shared and independent winners, support, confidence and each block's contribution to the winning margin
- **AND** it distinguishes midpoint composition from foreground, background and mixed source footprints in each endpoint for the shared winner

#### Scenario: Weak evidence at a boundary

- **WHEN** a block has no common coarse samples or several equal minima
- **THEN** the report records absent support or a tie separately from unique agreement and unique disagreement
- **AND** the replay uses the existing ambiguous search behavior and counts any global rescue or repeat-A fallback in the score

#### Scenario: Paired background accounting

- **WHEN** the 48 native and mirrored parallax cases run across 127×73, 320×180 and separately selected 1280×720
- **THEN** each target reports replay minus shared RGB SAE by layer, block composition and evidence category, with gains and losses separate
- **AND** pixel counts and errors reconcile with direct layer and frame scores for each run
- **AND** the six existing crop selections and the four inherited blocks of native 64×48 target 5 link both coarse estimates to refinement, inheritance, sampling and signed layer errors

#### Scenario: Reproducible reports

- **WHEN** the report runs twice on identical fixtures
- **THEN** the diagnostic rows match and existing scores and crop selections remain unchanged

#### Scenario: Invalid diagnostic invocation

- **WHEN** the diagnostic is combined with an unknown option
- **THEN** the command exits nonzero with a usage diagnostic before emitting scores

### Requirement: Isolate support restrictions on confidence inheritance

The optional synthetic comparison SHALL evaluate three restrictions on corrected inheritance with the same shared seed, refinement, veto and full-size global estimate. Predictions SHALL depend only on endpoints and timing.

#### Scenario: No independent support
- **WHEN** corrected would inherit and the output block contributes no common coarse position
- **THEN** A and C withhold inheritance while B keeps the corrected decision

#### Scenario: Strong independent disagreement
- **WHEN** corrected would inherit and the quadrant has a unique strong winner differing from the shared displacement
- **THEN** B and C withhold inheritance while A keeps the corrected decision

#### Scenario: Other evidence
- **WHEN** the nonempty quadrant agrees, ties or disagrees without strong confidence, or corrected would not inherit
- **THEN** all three preserve the corrected decision

#### Scenario: Recovery
- **WHEN** a restriction removes inheritance
- **THEN** the original refined confidence applies and changed pixels without usable local motion use reliable global recovery or repeat A if recovery fails

### Requirement: Compare global search scales independently

The comparison SHALL pair full and half-resolution global scoring for half search, original, corrected, veto-only and policies A, B and C. It SHALL preserve each method's local field and report global displacement in output pixels, exposure, reliability, support, ties and sampling counts.

#### Scenario: Reduced scoring
- **WHEN** both reduced axes exceed eight pixels
- **THEN** the 289 signed shifts use the reduced four-pixel interior, existing exposure correction, tie order and confidence thresholds with actual sample counts
- **AND** only the displacement components double before full-size reconstruction

#### Scenario: Empty reduced interior
- **WHEN** a valid full-size pair has no reduced common global positions
- **THEN** the reduced estimate is unavailable and changed pixels without usable local motion repeat A

#### Scenario: Paired quality
- **WHEN** routine and explicit 720p suites run on the same synthetic targets
- **THEN** the report identifies all 48 parallax cases and gives per-target RGB SAE and signed differences by layer, including gains, losses and equal pixels
- **AND** layer totals reconcile to frames and all sampling decisions count, including fallback
- **AND** HUD, ring and both one-sided strips are scored separately on their corresponding targets

#### Scenario: Reproduction and compatibility
- **WHEN** the experiment is repeated with identical inputs
- **THEN** results match and existing default reports, diagnostic results and six crop selections remain unchanged

#### Scenario: Invalid request
- **WHEN** an unknown option accompanies the experiment or a pair has invalid storage or timing
- **THEN** the runner reports an error before emitting scores for the invalid request

### Requirement: Stress global recovery with fixed Half Search motion

The optional synthetic CPU experiment SHALL compare full and reduced global scoring with identical Half Search local estimates, endpoints, timing and reconstruction rules. Only scoring may use the known displacement, exposure, texture labels and withheld midpoint.

#### Scenario: Signed odd motion
- **WHEN** odd horizontal, vertical and diagonal endpoint translations and matched even controls run
- **THEN** the report shows the intended displacement and both estimates in original pixel units, including signed component errors
- **AND** the reference represents half the intended displacement without rounding it to a whole pixel

#### Scenario: Exposure variation
- **WHEN** the same motion runs at zero, positive and negative additive exposure changes
- **THEN** both paths report estimated exposure in RGB units and score one-sided samples separately from bilateral samples
- **AND** clipped intensity cases remain identifiable separately from unsaturated controls

#### Scenario: Aliasing
- **WHEN** high-frequency textures run at different phases relative to the reduction grid
- **THEN** each phase reports support, minimum multiplicity, reliability and the selected displacement at both scales
- **AND** a tied global minimum cannot rescue a changed pixel without trusted local motion

#### Scenario: Global recovery and fallback
- **WHEN** a changed pixel has no trusted local motion
- **THEN** each path uses its own reliable global estimate if a footprint is available and otherwise repeats A
- **AND** stationary and locally reconstructed pixels retain identical RGB and decisions across the two paths

### Requirement: Account for paired stress results

The synthetic report SHALL identify every case and reconcile reduced minus full RGB SAE with per-pixel changes and sampling transitions. Existing reports and crop selection SHALL remain reproducible.

#### Scenario: Complete paired run
- **WHEN** routine or separately selected 720p cases run
- **THEN** each case reports both frame scores, gains, losses, equal-error pixels and changed RGB pixels
- **AND** disjoint border and interior totals and sampling transition counts each reconcile to the frame, including fallback

#### Scenario: Repeated runs
- **WHEN** identical valid cases run twice
- **THEN** reports match exactly

#### Scenario: Invalid request
- **WHEN** the stress option is combined with an unknown option
- **THEN** the runner exits nonzero with a usage diagnostic before emitting scores


### Requirement: Verify sparse global recovery against full scoring

The optional synthetic CPU comparison SHALL evaluate all 289 original shifts on common sparse positions and compare direct sparse and certified estimates with full scoring. The certified path SHALL use only endpoint evidence and at most twelve full candidate evaluations. Every accepted estimate MUST match a reliable full winner in displacement, exposure and winning cost.

#### Scenario: Reliable odd displacement
- **WHEN** sparse evidence and complete finalist scores prove the full confidence rule for an odd translation
- **THEN** the certified path uses that original-pixel displacement and its full-support exposure for eligible recovery
- **AND** stationary and trusted local results remain unchanged across methods

#### Scenario: An omitted competitor could tie
- **WHEN** a fully scored candidate has zero cost and an unevaluated candidate still has a zero lower bound at the comparison limit
- **THEN** the result is inconclusive unless ambiguity is already proven
- **AND** a changed pixel without trusted local motion repeats A

#### Scenario: Proven ambiguity
- **WHEN** two fully scored candidates have zero cost
- **THEN** the result is rejected as ambiguous and no global rescue occurs
- **AND** the report distinguishes observed ties and bounds from exact full-grid diagnostics

#### Scenario: Independent prediction
- **WHEN** the reference, labels or comparison oracle change while endpoints and timing remain fixed
- **THEN** sparse estimates, decisions and predictions remain identical

### Requirement: Account for sparse screening outcomes

The synthetic report SHALL distinguish accepted estimates, proven rejections and inconclusive searches. It SHALL show errors, global usage, missed and incorrect rescues, fallback and actual comparison counts per pair for direct and certified scoring against the full control.

#### Scenario: Identical colors conceal a missed rescue
- **WHEN** full scoring rescues a pixel and the candidate repeats A with identical RGB
- **THEN** the report counts the route change and missed rescue with zero RGB difference and zero error delta

#### Scenario: Repeated paired run
- **WHEN** identical routine runs compare the stress and layered fixtures twice
- **THEN** reports are identical and frame scores reconcile with disjoint region and transition totals
- **AND** selecting 720p separately uses the same case identities at the larger extent

#### Scenario: Invalid comparison
- **WHEN** storage, timing or the sampling budget is invalid
- **THEN** the comparison rejects the input before modifying outputs or emitting scores for it

#### Scenario: Unsupported option
- **WHEN** the sparse mode is combined with an unknown option
- **THEN** the runner reports usage and exits unsuccessfully before printing results


### Requirement: Preserve full global recovery under progressive scoring

The optional synthetic host comparison SHALL preserve full global reliability and every reliable winner's displacement, exposure and cost for both uniform and extrema-first scheduling. Predictions SHALL use only endpoint evidence and fixed Half Search local motion. Unresolved decisions MUST continue to proof or full evaluation regardless of the comparison target.

#### Scenario: Late reliable winner
- **WHEN** a reliable shift appears after twelve complete rivals and the pair exceeds its comparison target
- **THEN** the progressive result still selects the full winner and reports the excess
- **AND** no pixel falls back solely because of the overrun

#### Scenario: Ambiguous periodic input
- **WHEN** two complete shifts have zero cost
- **THEN** global motion is rejected and changed pixels without trusted local support repeat A
- **AND** partial evidence is distinguished from exact full second cost and tie count

#### Scenario: Unique zero on isolated detail
- **WHEN** a translated marker gives one exact match and a positive second cost below the ordinary confidence gap
- **THEN** both schedules recover the full shift even when their initial samples miss the marker

#### Scenario: Independent evaluation
- **WHEN** the oracle table, labels or withheld reference change with fixed endpoints and timing
- **THEN** scheduling, work counts, recovery decisions and predicted bytes remain identical

### Requirement: Audit progressive scoring per pair

The synthetic comparison SHALL report per-pair comparisons, decision mismatches, incorrect and missed rescues, fallback transitions, changed RGB pixels and regional and frame RGB absolute error against the same reference. Each progressive schedule MUST match every control pixel's route and RGB.

#### Scenario: Unchanged color masks a route difference
- **WHEN** an audit control substitutes repeat A for a global rescue of identical color
- **THEN** it records a missed rescue and fails route parity even with zero changed bytes and unchanged error

#### Scenario: Repeated suite
- **WHEN** the routine 127×73 and 320×180 suites and separately selected 1280×720 suite run twice
- **THEN** each extent yields identical reports for 16 stress, 24 layer and six focused pairs per schedule
- **AND** disjoint regional and transition counts reconcile with frame totals and prior modes retain their outputs

#### Scenario: Invalid comparison
- **WHEN** storage, layout, timing or options are invalid
- **THEN** the comparison fails with a diagnostic before modifying prediction buffers or emitting scores

### Requirement: Preserve recovery with confidence-bounded pruning

The optional synthetic host comparison SHALL pair full compensated scoring, existing extrema-first scoring and confidence-bounded extrema-first scoring with identical Half Search local motion. Both progressive paths MUST match full reliability, accepted displacement, exposure and cost, every reconstruction route and every RGB byte. S denotes the full number of RGB channel samples per shift.

#### Scenario: A late winner meets the exact margin
- **WHEN** a first complete cost of 12S precedes a rival with lower bound 11S and a late winner costing 9S, with all other costs above 12S
- **THEN** the bounded search may discard the rival at equality and accepts the same late winner as full scoring

#### Scenario: A rival prevents recovery by one unit
- **WHEN** the same rival instead finishes at 11S minus one with the winner still at 9S
- **THEN** the bounded search rejects global recovery and changed pixels without trusted local motion repeat A

#### Scenario: Zero cost remains possible
- **WHEN** an expensive pilot leader precedes an exact match and another shift still has zero lower bound
- **THEN** the comparison distinguishes a unique exact match from duplicate zeros before permitting recovery

#### Scenario: Prediction remains independent
- **WHEN** the control table, midpoint or labels change while endpoints and timestamps stay fixed
- **THEN** candidate ordering, pruning, work counts and predictions remain identical

### Requirement: Report the effect of the confidence bound

The comparison SHALL distinguish observed partial-search diagnostics from exact full scores, report work and parity per pair, and separate the frozen corpus from adversarial controls. The 30% comparison target SHALL never terminate an unresolved search.

#### Scenario: Repeatable paired evidence
- **WHEN** routine and separately selected 720p comparisons run twice
- **THEN** reports match for 46 frozen pairs at each of 127×73, 320×180 and 1280×720
- **AND** each identifies additional pruning, phase depth, comparison and traffic differences against extrema-first and the signed margin against the target

#### Scenario: A positive tie exhausts the search
- **WHEN** every shift costs 9S on a uniform color pair
- **THEN** both progressive paths report the pilot plus all 289 complete traversals, reject recovery and expose the budget excess separately from the frozen results

#### Scenario: Invalid comparison
- **WHEN** an invalid layout, storage range, timestamp or incompatible option is supplied
- **THEN** the comparison fails with a diagnostic before writing predictions or printing scores
