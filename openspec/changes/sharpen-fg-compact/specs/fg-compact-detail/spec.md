# Spec Delta

## Purpose
Recover fine details in stable Compact output without disturbing real frame history or exceeding the existing memory budget.

## ADDED Requirements

### Requirement: Adaptive detail recovery
The opt-in detail profile SHALL apply bounded, locally adaptive enhancement to real and generated images at presentation while preserving the temporal resolve and HUD.

#### Scenario: Moving edge
- **WHEN** the viewer presents a generated midpoint and its real endpoint
- **THEN** enhance both using local image data, bound the result to the neighborhood range and keep the enhancement out of subsequent history

#### Scenario: Flat surface
- **WHEN** the neighborhood is constant
- **THEN** leave its color unchanged

#### Scenario: Default build
- **WHEN** detail recovery is disabled
- **THEN** retain the selected profile's presentation behavior

### Requirement: Bounded playback
The viewer SHALL preserve the 256 MiB tracked allocation cap with no additional effect surfaces and target 60 displayed FPS at 3840×2160.

#### Scenario: Hangar playback
- **WHEN** the four lighting modes complete
- **THEN** report measured display rates, GPU costs, peak owned bytes and imported bytes separately

#### Scenario: Incomplete capture
- **WHEN** a required motion crop or UHD pair is missing
- **THEN** identify the missing evidence and withhold a complete stability comparison
