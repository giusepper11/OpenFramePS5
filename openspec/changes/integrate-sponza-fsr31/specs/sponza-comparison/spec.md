# Spec Delta

## Purpose

Compare classic FSR reconstruction and frame generation while moving through Sponza.

## ADDED Requirements

### Requirement: Independent controls
The viewer SHALL toggle upscaling with Square and frame generation with Triangle independently on rising button edges.

#### Scenario: All combinations
- **WHEN** Square, Triangle, Square and Triangle are pressed from bypass
- **THEN** the modes are upscale, combined, external generation and bypass in order

#### Scenario: Held button
- **WHEN** a button remains held across real frames
- **THEN** only the first frame switches mode

### Requirement: Safe interpolation
The viewer SHALL reset history on a camera cut or mode change and use real images alone on effect failure.

#### Scenario: Continuous motion
- **WHEN** generation is enabled with a valid pair
- **THEN** the generated midpoint precedes the new real image

#### Scenario: Broken history
- **WHEN** the camera cuts or effects change
- **THEN** no midpoint bridges the discontinuity

#### Scenario: Unsupported effects
- **WHEN** effect initialization or dispatch fails
- **THEN** the viewer indicates fallback and presents available raster frames

### Requirement: Comparison display
The viewer SHALL overlay active modes and separately measured real and shown FPS after effects.

#### Scenario: Confirmed frames
- **WHEN** a measurement window contains real and generated flips
- **THEN** only confirmed flips count toward shown FPS and generated flips do not count toward real FPS
