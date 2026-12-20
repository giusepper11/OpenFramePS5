# Spec Delta

## ADDED Requirements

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
