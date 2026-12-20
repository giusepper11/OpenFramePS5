## Purpose
Record a read-only PS5 memory baseline and preserve the meaning and scope of each observed counter.

## ADDED Requirements

### Requirement: Manual launch and observation
The monitor SHALL collect timestamped memory observations without launching, closing or modifying a title, probing allocations or changing memory reservations.

#### Scenario: Menu baseline
- **WHEN** the console is idle and the collector is saving fresh memory samples
- **THEN** report observed counters and limitations before inviting the operator to launch GTA VI manually

#### Scenario: No usable telemetry
- **WHEN** the source is inaccessible or provides only title information
- **THEN** report memory monitoring as unavailable and withhold the readiness signal

### Requirement: Scoped evidence
The trace SHALL distinguish unsupported or failed measurements from valid zero readings and identify the observed allocation context when known.

#### Scenario: Unverified scope
- **WHEN** telemetry reports a pool size, largest free range, external process statistic or resident memory
- **THEN** preserve its meaning and keep available game memory unknown unless directly verified in the appropriate context

#### Scenario: Temporary outage
- **WHEN** a sample cannot be obtained during a transition
- **THEN** preserve the gap and exclude invalid observations from memory minima
