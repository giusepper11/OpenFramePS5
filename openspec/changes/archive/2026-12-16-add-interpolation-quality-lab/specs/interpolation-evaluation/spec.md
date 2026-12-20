# Interpolation Evaluation Delta

## Purpose

Compare color-only midpoint predictions against withheld synthetic images
under repeatable host conditions, with explicit accounting for resets.

## ADDED Requirements

### Requirement: Withhold intermediate images

The laboratory SHALL generate seven 64×48 RGB8 frames per scene at nominal
60 Hz, indexed 0 through 6. Each method SHALL receive only successive even
endpoints, their dimensions and timing. The scorer SHALL compare predictions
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
