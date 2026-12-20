# Spec Delta

## ADDED Requirements

### Requirement: Account for progressive global scoring work

The optional host report SHALL compare synthetic full and progressive workloads under identical Half Search assumptions. It SHALL distinguish observed visits from conservative worst-case estimates, report signed comparison margins, preprocessing, ranking and histogram work, logical traffic and peak live bytes, and keep device performance claims separate.

#### Scenario: All candidates need complete support
- **WHEN** a pilot uses P pixel comparisons and each of 289 candidates subsequently visits all N interior positions
- **THEN** the total is P + 289N including every reread
- **AND** the comparison margin is floor(3 × 289N / 10) minus that total

#### Scenario: Early pruning
- **WHEN** a measured trace includes partial candidates and candidates skipped after proven ambiguity
- **THEN** the report counts only actual progressive visits plus the entire pilot and separately accounts for any extrema scan
- **AND** preprocessing, temporary storage and reductions remain visible even when comparisons are below budget

#### Scenario: Repeatable workload envelope
- **WHEN** the optional estimator runs twice without a GPU
- **THEN** both orders produce identical estimates across runs at 720p, 1080p and 2160p with unchanged local work
- **AND** the full comparison count at 720p is 261,736,896 against a target of 78,521,068 and earlier report modes remain unchanged

#### Scenario: Invalid accounting
- **WHEN** a layout is invalid, a trace exceeds its support, counts are inconsistent or arithmetic overflows
- **THEN** estimation fails with a diagnostic and emits no valid estimate for that input
