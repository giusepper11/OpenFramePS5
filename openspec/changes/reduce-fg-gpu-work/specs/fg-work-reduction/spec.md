## ADDED Requirements

### Requirement: Avoid redundant work
The recorder SHALL retain the full interpolation algorithm while avoiding duplicate transfers and unnecessary clears.

#### Scenario: Combined viewer
- **WHEN** FSR and FG use the same depth and motion inputs
- **THEN** both stages use the same uploaded images and layer history remains valid

#### Scenario: Independent generation
- **WHEN** FSR is bypassed or a reset occurs
- **THEN** generation receives valid inputs and preserves required initialization

### Requirement: Matched hardware evaluation
Each viewer SHALL report complete GPU timing and allocation data and replay reference comparisons after timing.

#### Scenario: UHD benchmarks
- **WHEN** the six cameras and four lighting profiles finish
- **THEN** report FPS, FG time including optical flow, allocation totals and real and midpoint quality separately
