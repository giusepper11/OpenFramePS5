# Spec Delta

## Purpose

Enable matched detail comparisons of the Sponza scene at full HD on the console.

## ADDED Requirements

### Requirement: Filtered materials
The viewer SHALL use 1024×1024 base color, normal and material maps with mipmaps, enabling anisotropy where supported.

#### Scenario: Valid scene
- **WHEN** a player views a surface obliquely
- **THEN** sampling uses mip filtering and lighting responds to its normal, roughness and metallic data

#### Scenario: Invalid pack
- **WHEN** the material payload is incomplete or from an incompatible version
- **THEN** loading fails before drawing

### Requirement: Matched comparison
The viewer SHALL preserve the main 540p to 1080p FSR and FG path and allow a locked viewpoint with native references.

#### Scenario: Compare a pose
- **WHEN** the player locks the camera and switches between baseline, FSR, 1080p and Native AA
- **THEN** the pose remains fixed, relevant history resets, and the HUD identifies the active mode and rates

#### Scenario: Return to main
- **WHEN** leaving the native reference profile
- **THEN** the previous FG setting returns and no midpoint spans the switch

### Requirement: Temporal detail
The viewer SHALL support adjustable RCAS after reconstruction, with jitter excluded from camera velocity.

#### Scenario: Stationary camera
- **WHEN** jitter changes with fixed camera matrices
- **THEN** geometry reports zero camera motion within numeric tolerance

#### Scenario: Jittered sample coverage
- **WHEN** the renderer applies the FSR jitter in render pixels
- **THEN** the unjittered location of a raster sample equals its center minus the jitter on both axes

#### Scenario: Change sharpness
- **WHEN** the player cycles RCAS during reconstruction
- **THEN** the viewer steps through disabled and three increasing levels and shows the active selection

### Requirement: Matched captures
The viewer SHALL store four HUD-free 1920×1080 real frames at one fixed pose.

#### Scenario: Capture from the controller
- **WHEN** the player presses L3 with effects available
- **THEN** the viewer saves nearest 540p, FSR without RCAS, FSR with 50% RCAS and native raster in a fresh numbered set
- **AND** both FSR images use the same 32 jitter phases starting from reset with FG off
- **AND** the viewer restores the prior mode, sharpness and camera lock after success or write failure

#### Scenario: First run
- **WHEN** the viewer starts with effects available
- **THEN** it attempts reserved sets 201 through 206 in camera order without controller input, skipping any set containing an existing image and preserving sets 101 through 106
- **AND** each set requires four completed writes and a failure stops the sequence
- **AND** the demo starts at camera 3 after automatic capture
