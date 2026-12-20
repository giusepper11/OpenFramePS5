# Interpolation Evaluation Delta

## ADDED Requirements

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
