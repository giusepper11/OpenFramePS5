# Spec Delta

## Purpose
Stabilize edges and reflections in Compact frame generation while preserving the existing owned memory limit and UHD output.

## ADDED Requirements

### Requirement: Stable real endpoints
The opt-in profile SHALL apply temporal anti-aliasing at 1920×1080 using valid real history and account for reactive reflections.

#### Scenario: Continuous motion
- **WHEN** consecutive real frames have valid corresponding surfaces
- **THEN** accumulate aligned samples and adjust history influence for reflective pixels

#### Scenario: Newly exposed surface
- **WHEN** the previous projection falls outside the image or fails depth validation
- **THEN** use current image data in the affected region

#### Scenario: History reset
- **WHEN** playback starts or a cut resets history
- **THEN** output one real frame independent of earlier content and omit the midpoint

#### Scenario: Missing required inputs
- **WHEN** required color, depth or motion data is absent
- **THEN** reject the frame without advancing history

### Requirement: Balanced presentation
The profile SHALL adapt generated frame sharpness to local content during 3840×2160 presentation.

#### Scenario: Alternating output
- **WHEN** a pair is displayed
- **THEN** bound midpoint enhancement to avoid overshoot and keep it out of the real frame history and HUD

### Requirement: Bounded execution
The profile SHALL cap tracked owned effect allocations at 268435456 bytes throughout creation, playback and replay.

#### Scenario: Insufficient budget
- **WHEN** an allocation would exceed the cap
- **THEN** refuse it without an unlimited retry

#### Scenario: Hardware evaluation
- **WHEN** all four Hangar lighting modes run on PS5
- **THEN** report measured display rates against the 60 FPS target, peak owned bytes and separate imported bytes
- **AND** compare real and generated images and motion crops with matched references or identify missing evidence
