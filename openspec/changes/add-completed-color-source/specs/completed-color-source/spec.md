## ADDED Requirements

### Requirement: Accept confirmed completed real color frames

The source SHALL accept valid descriptors from an explicit producer for
one configured view. A successful acquire callback SHALL represent both
readiness and retention of an immutable surface. Rejected or pending
acquisition SHALL leave source history and the output unchanged.

#### Scenario: First frame and pending successor

- **WHEN** a first completed frame is accepted and the next frame is not ready
- **THEN** the first returns WARMUP, the next returns PENDING and the first lease remains retained

#### Scenario: Valid pair

- **WHEN** two distinct consecutive completed color frames have compatible metadata and increasing timestamps
- **THEN** the source returns PAIR with the older and newer descriptors in source order

### Requirement: Enforce lease lifetime

The source SHALL hold both pair leases until the caller confirms consumer
retirement. It SHALL reject reuse of the currently retained surface and
shall not advance, reset or destroy an outstanding pair.

#### Scenario: Outstanding pair

- **WHEN** a consumer has a pair and has not confirmed retirement
- **THEN** another offer, reset and destroy return BUSY without releasing either lease

#### Scenario: Finish a pair

- **WHEN** the consumer confirms retirement and requests history retention
- **THEN** the older lease is released and the current lease is retained for the next offer

#### Scenario: Discard a pair

- **WHEN** the caller confirms retirement and requests no retained history
- **THEN** both leases are released and the next valid offer returns WARMUP

### Requirement: Reject invalid inputs and reset discontinuities

The source SHALL reject invalid descriptors, unsupported versions and
metadata, stale IDs, non-increasing timestamps, or a different view.
A gap in frame IDs or change in compatible image metadata SHALL start a
new history. Explicit reset SHALL release the retained frame when no pair
is outstanding and permit a new timeline.

#### Scenario: Skipped frame or changed image metadata

- **WHEN** a valid completed frame has a skipped ID or changed extent, format, transfer or layout
- **THEN** the prior lease is released and the new frame returns WARMUP without a pair

#### Scenario: Reused surface or unknown format

- **WHEN** an offered frame repeats the currently leased handle or has an unknown format
- **THEN** it is rejected and retained history does not change
