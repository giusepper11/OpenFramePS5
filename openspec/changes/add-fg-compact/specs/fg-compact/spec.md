# Spec Delta

## Purpose
Provide an opt-in standalone frame generator for memory-constrained PS5 viewer experiments.

## ADDED Requirements

### Requirement: Standalone interpolation
Compact mode SHALL process 1920×1080 color, depth and motion without constructing or dispatching the temporal upscaler. Optical flow SHALL operate in the compact image domain.

#### Scenario: Consecutive real frames
- **WHEN** a valid second endpoint follows the previous real frame
- **THEN** produce a midpoint before the new real frame and retain only real endpoints as history

#### Scenario: Reset
- **WHEN** history is invalidated or the first real frame arrives
- **THEN** present the real image without a stale midpoint

#### Scenario: Invalid input
- **WHEN** required inputs are absent or a requested mode is unsupported
- **THEN** reject the operation without advancing generation history

### Requirement: Bounded owned resources
Compact mode SHALL keep tracked owned effect allocations at or below 268435456 bytes throughout creation and playback. Report borrowed inputs, imported VideoOut and driver overhead as outside this accounting scope.

#### Scenario: Exceeding the cap
- **WHEN** a new owned allocation would exceed the remaining budget
- **THEN** refuse it before allocation and allow clean teardown without retrying under an unlimited budget

#### Scenario: Sustained operation
- **WHEN** a compact run completes
- **THEN** report live and peak tracked bytes and identify any separately accounted resources

### Requirement: UHD presentation and validation
The compact viewers SHALL spatially expand real and generated images to 3840×2160 on the GPU and target 60 displayed frames per second including midpoints.

#### Scenario: Hardware run
- **WHEN** the Sponza cameras and Hangar lighting modes are exercised on PS5
- **THEN** report observed display rates per section, optical flow cost and memory alongside internal and output dimensions

#### Scenario: Quality comparison
- **WHEN** matched reference images are available
- **THEN** evaluate real and generated images separately and disclose any quality differences or missing evidence
