# Spec Delta

## Purpose

Compare the work and memory demands of candidate PS5 interpolation pipelines
with reproducible synthetic estimates before committing to a GPU implementation.

## ADDED Requirements

### Requirement: Compare search workloads at equal output sizes

The host estimator SHALL report deterministic synthetic estimates for full,
half-resolution and hierarchical motion at 1280×720, 1920×1080 and 3840×2160.
Each result SHALL identify output and search extents, candidate counts by
level and global pixel comparisons separately from block candidates.

#### Scenario: Baseline control

- **WHEN** the full search uses 64×48 pixels, 8×8 blocks and 289 shifts
- **THEN** it reports 48 blocks and 13,872 block candidates
- **AND** global comparisons cover 56×40 pixels for each of 289 shifts

#### Scenario: Partial blocks

- **WHEN** half-resolution search is evaluated for 127×73 output
- **THEN** its 64×37 search field covers 40 blocks and the output remains 127×73

#### Scenario: No GPU available

- **WHEN** the comparison runs twice without a graphics runtime
- **THEN** both reports contain the same nine variant and resolution combinations and identify all results as synthetic estimates without measured GPU timing

### Requirement: Account for simultaneous storage

The model SHALL report peak live bytes and logical bytes read and written
per pair under explicit format, stride, lifetime and slot assumptions.
It SHALL distinguish borrowed storage, persistent history, scratch and
diagnostics and count each live allocation once.

#### Scenario: Concurrent slots

- **WHEN** two overlapping slots each use 1024 scratch bytes alongside a single shared 256-byte history with no other live storage
- **THEN** peak storage is 2304 bytes and falls to 1280 bytes with serial scratch reuse

#### Scenario: Invalid estimate

- **WHEN** a dimension or slot count is zero, a stride is too short or a total exceeds the supported integer range
- **THEN** estimation fails with a diagnostic and emits no valid estimate for that input
