# Spec Delta

## Purpose
Evaluate interpolated motion, application latency and flip spacing in the UHD viewer.

## ADDED Requirements

### Requirement: Matched motion
The viewer SHALL capture the two adjacent real outputs, the interpolated output and a native reference at the intermediate pose.

#### Scenario: Camera in motion
- **WHEN** a deterministic motion case reaches its measurement pair
- **THEN** all four UHD images are saved without HUD and existing captures are preserved

### Requirement: Presentation trace
The viewer SHALL run the same six viewpoints with FSR and with FSR plus FG, without image writes during timing.

#### Scenario: Camera cut
- **WHEN** the camera changes
- **THEN** a real frame starts the new segment without interpolation across the cut

#### Scenario: Deferred real flip
- **WHEN** a new render begins before the previous flip is confirmed
- **THEN** the viewer retains the previous frame's original camera-sample and submission times until confirmation of its tag
- **AND** offline analysis distinguishes observation time from verified presentation time
