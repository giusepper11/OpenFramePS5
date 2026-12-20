# Spec Delta

## Purpose

Provide a standalone console baseline for interactive 3D rendering and visual comparison.

## ADDED Requirements

### Requirement: Local scene

The viewer SHALL use a local scene pack with indexed geometry, base color textures and six camera poses.

#### Scenario: Valid input
- **WHEN** a pack converted from MainSponza is opened
- **THEN** the renderer draws a textured depth-tested view from camera 3

#### Scenario: Invalid input
- **WHEN** the pack is missing or truncated
- **THEN** loading fails before drawing and reports an error

### Requirement: Navigation

The viewer SHALL offer automatic camera motion and manual control.

#### Scenario: No controller
- **WHEN** no controller input is available at startup
- **THEN** the viewer cycles through the six viewpoints

#### Scenario: Manual motion
- **WHEN** the player moves a stick outside its dead zone
- **THEN** the viewer hands camera control to the player

### Requirement: Independent title

The image SHALL keep the existing diagnostic title intact.

#### Scenario: Local installation
- **WHEN** installing the viewer alongside the RADV probe
- **THEN** the viewer uses a different title ID and a separate image with its own scene pack
