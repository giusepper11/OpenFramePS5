## Purpose
Use selective storage precision for the local UHD RADV viewers.

## ADDED Requirements

### Requirement: Compatible storage formats
The FP16 viewer SHALL match image views, storage instructions and descriptor formats while preserving FP32 reconstruction history.

#### Scenario: Rotating display endpoints
- **WHEN** real endpoints exchange roles after a frame
- **THEN** both use identical storage and the next presentation uses a matching shader

#### Scenario: Disabled feature
- **WHEN** the precision option is disabled
- **THEN** the original FP32 storage profile remains available

### Requirement: Matched measurements
The comparison SHALL separate actual allocation deltas from estimated changes in referenced bytes.

#### Scenario: UHD quality
- **WHEN** measurements have finished
- **THEN** real and interpolated images are compared separately against matched references and missing images are reported
