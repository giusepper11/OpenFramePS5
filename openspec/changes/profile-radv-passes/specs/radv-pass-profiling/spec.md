## Purpose
Identify resource and execution costs of OpenFrame's Vulkan passes.

## ADDED Requirements

### Requirement: Pass timing
The profiling build SHALL identify each recorded effect interval and report GPU timing validity, sample counts and durations.

#### Scenario: Missing timestamp support
- **WHEN** timestamps cannot be collected
- **THEN** the report distinguishes missing samples from zero GPU time

#### Scenario: Repeated shader
- **WHEN** a shader executes at multiple pyramid levels
- **THEN** the records identify the levels separately

### Requirement: Resource accounting
The report SHALL separate actual OpenFrame resource allocations from external presentation storage and count each backing allocation once per pass.

#### Scenario: Shared image
- **WHEN** two passes use one image
- **THEN** both show its footprint while the live total counts its allocation once

### Requirement: Reproducible UHD run
Both viewer profiles SHALL use 1920x1080 inputs and 3840x2160 output with FSR and FG, exclude warmup and identify completed sections.

#### Scenario: Full run
- **WHEN** both viewers finish
- **THEN** the reports contain six Sponza cameras and four Hangar lighting profiles with separate sample counts
