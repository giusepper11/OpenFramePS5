## Purpose
Bound temporary resource use in the synchronous viewer backend.

## ADDED Requirements

### Requirement: Optional allocation lifetime
The backend SHALL release readback storage when direct display resumes and only keep correction storage while required.

#### Scenario: Probe to direct
- **WHEN** the caller returns from a linear probe to direct scanout
- **THEN** the next completed pair no longer retains staging and encoding allocations

#### Scenario: Correction toggle
- **WHEN** correction resumes during FG
- **THEN** the previous depth remains valid for the next corrected pair

### Requirement: Sequential reuse
A synchronous viewer SHALL share the FP32 output with the later FG result only after all prior consumers finish.

#### Scenario: Shared output
- **WHEN** a measured UHD pair uses FSR followed by FG
- **THEN** the profiler counts one backing allocation across both roles and history remains independent

#### Scenario: Reference comparison
- **WHEN** matched real and generated frames are tested
- **THEN** the comparison covers both types in both viewers and reports any pixel differences
