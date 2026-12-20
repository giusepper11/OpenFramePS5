## ADDED Requirements

### Requirement: Owned memory caps
A limited RADV context SHALL refuse owned requests exceeding its byte cap before allocating memory.

#### Scenario: Boundary and overflow
- **WHEN** a request equals the remaining space or exceeds it
- **THEN** accept equality and reject excess without arithmetic wraparound

#### Scenario: Partial creation
- **WHEN** a viewer trial reaches the cap during initialization
- **THEN** report the denied size, release partial resources and verify zero tracked bytes and handles before another trial

#### Scenario: Unrestricted reference
- **WHEN** the normal viewer is built without diagnostics
- **THEN** no artificial budget applies

### Requirement: In-process telemetry
The diagnostic viewers SHALL distinguish owned byte counts from direct range and flexible memory readings.

#### Scenario: Invalid observation
- **WHEN** the local range call fails or returns an invalid extent
- **THEN** preserve the error or invalid status and never use the value as available space

#### Scenario: Application lifecycle
- **WHEN** the viewer runs
- **THEN** record startup, trial outcomes, reference playback and teardown in that viewer's own context
