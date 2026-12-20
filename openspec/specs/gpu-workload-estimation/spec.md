# gpu-workload-estimation Specification

## Purpose

Compare the work and memory demands of candidate PS5 interpolation pipelines
with reproducible synthetic estimates before committing to a GPU implementation.

## Requirements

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

### Requirement: Compare the cost of local evidence and global resolution

The host estimator SHALL offer a separate deterministic synthetic comparison for half, original, corrected, veto-only and the three restricted inheritance policies at both global scales. Each row SHALL identify local and global extents, block candidates, independent rankings, global pixel comparisons, logical reads and writes, and peak live bytes under stated lifetime assumptions.

#### Scenario: Global scoring only
- **WHEN** global scoring for 1280×720 output changes from full to reduced
- **THEN** comparisons change from 289 × 1272 × 712 to 289 × 632 × 352 with identical local candidate counts
- **AND** storage and traffic account for each shared allocation once and identify any extra live buffers

#### Scenario: Independent evidence
- **WHEN** the policy requires a strong independent winner
- **THEN** the estimate distinguishes additional quadrant ranking and storage from shared sample comparisons and states the assumed reuse
- **AND** a support-only restriction does not require independent candidate rankings

#### Scenario: Portable estimates
- **WHEN** the optional comparison runs twice without a GPU
- **THEN** both reports match at 720p, 1080p and 2160p and distinguish estimates from hardware measurements
- **AND** default invocation retains its nine existing rows

#### Scenario: Invalid workload
- **WHEN** dimensions, stride, slot count, global scale or arithmetic exceed the supported domain
- **THEN** the estimator rejects the request with a diagnostic and no valid estimate for that input


### Requirement: Bound sparse global comparison work

The optional synthetic workload report SHALL compare full, direct sparse and worst-case certified global scoring with identical Half Search local work. Each row SHALL report support, screening and rescoring comparisons, budget margin, logical traffic and peak live bytes, including temporary ranking storage. Estimates SHALL remain separate from device measurements.

#### Scenario: Worst-case verification at 720p
- **WHEN** all twelve finalists are rescored at 1280×720
- **THEN** screening costs 289 × 636 × 356 comparisons and verification adds 12 × 1272 × 712, including all rereads
- **AND** the total is 76,302,192 against a limit of 78,521,068

#### Scenario: Partial cells
- **WHEN** the output is 127×73
- **THEN** the sparse support is 1,980 positions out of 7,735 and twelve complete rereads bring the total to 665,040 comparisons

#### Scenario: Repeatable estimates
- **WHEN** the optional report runs twice without a GPU
- **THEN** the 720p, 1080p and 2160p estimates match exactly and preserve the baseline block work
- **AND** existing default and policy reports remain unchanged

#### Scenario: Invalid estimate
- **WHEN** an invalid layout, unsupported finalist count, empty support or arithmetic overflow would invalidate the estimate
- **THEN** the model reports an error and returns no valid estimate for that input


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
