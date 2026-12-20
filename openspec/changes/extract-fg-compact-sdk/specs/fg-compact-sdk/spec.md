# Spec Delta

## Purpose

Allow a renderer to integrate guarded Compact frame generation independently of the sample viewers.

## ADDED Requirements

### Requirement: Independent C integration
The optional Vulkan/RADV static library SHALL expose a C99 interface usable without either viewer or the full upscaler.

#### Scenario: Independent consumer
- **WHEN** a separate C program uses the public headers, archive and documented dependencies
- **THEN** it builds and links without viewer sources or private viewer headers

#### Scenario: Default build
- **WHEN** the optional target is disabled
- **THEN** the CPU library builds without Vulkan

### Requirement: Borrowed frame resources
The API SHALL accept borrowed 1920×1080 color, motion and depth inputs, a scene-specific far plane and optional layers for guarded 3840×2160 output.

#### Scenario: Valid pair
- **WHEN** consecutive valid endpoints and two available slots are provided
- **THEN** the guarded pair writes the midpoint followed by the current real frame, including slot wraparound

#### Scenario: History reset
- **WHEN** the first frame arrives or history is reset
- **THEN** only the real output is written

#### Scenario: Invalid input
- **WHEN** a required input is absent
- **THEN** the call fails without advancing history

#### Scenario: Teardown
- **WHEN** the renderer releases the Compact context after GPU completion
- **THEN** borrowed resources remain owned by the renderer

### Requirement: Comparable viewer telemetry
Both viewers SHALL use the same public API and expose GPU timing and tracked effect memory with a 256 MiB ceiling on owned allocations.

#### Scenario: Budget exhaustion
- **WHEN** an owned allocation would exceed 268435456 bytes
- **THEN** the library refuses it before allocation

#### Scenario: PS5 profile 19
- **WHEN** Sponza and Hangar RT run profile 19 on PS5
- **THEN** report each section's observed UHD display rate including generated frames against the 60 FPS target, GPU timing and peak tracked bytes separately from borrowed resources and host test results
