## Purpose
Provide stable presentation with a GPU overlay and recover newly visible surfaces in interpolated frames.

## ADDED Requirements

### Requirement: Direct HUD output
Direct presentation SHALL composite a supplied HUD after interpolation without requiring CPU image readback during timing.

#### Scenario: Capped visible HUD
- **WHEN** a generated and real pair is presented
- **THEN** both slots receive the same HUD and capture references stay clean

### Requirement: Adaptive sampling and uncovered regions
The backend SHALL adjust FG sampling within a bounded budget and use layer information to reconstruct exposed background.

#### Scenario: Foreground moves across a rear surface
- **WHEN** the camera path reveals previously covered pixels
- **THEN** the resolve uses available rear coverage and motion and the viewer records confirmed presentation times for comparison
