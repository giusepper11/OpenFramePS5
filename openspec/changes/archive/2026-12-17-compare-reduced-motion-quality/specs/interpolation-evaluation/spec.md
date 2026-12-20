# Spec Delta

## ADDED Requirements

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
