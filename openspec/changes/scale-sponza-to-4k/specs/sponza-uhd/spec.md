# Spec Delta

## Purpose
Measure the cost and visual quality of UHD reconstruction on PS5 with reproducible views.

## ADDED Requirements

### Requirement: UHD presentation
The viewer SHALL reconstruct 1920×1080 to 3840×2160 with FSR 3.1.6 and support FG at output resolution.

#### Scenario: Combined tour
- **WHEN** the tour runs with both effects enabled
- **THEN** it presents UHD frames, skips interpolation across resets and reports real and confirmed display rates separately

#### Scenario: Overlapped presentation
- **WHEN** a real frame follows a confirmed midpoint
- **THEN** rendering may continue with one pending flip and the viewer confirms that tag before counting the frame or submitting another

#### Scenario: Native reference
- **WHEN** the viewer selects native raster
- **THEN** geometry renders directly at UHD without interpolation

### Requirement: Repeatable comparison
The viewer SHALL isolate capture time from performance samples.

#### Scenario: First run
- **WHEN** capture sets 301 through 306 are free
- **THEN** it saves a HUD-free nearest, FSR, sharpened FSR and native UHD frame per view before measuring the tour
- **AND** existing images remain intact
