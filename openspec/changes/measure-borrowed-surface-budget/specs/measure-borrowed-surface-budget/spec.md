## ADDED Requirements

### Requirement: Measure incremental GPU storage

The lab SHALL record requests, releases, high water mark and outstanding bytes and SHALL report the measured difference from baseline.

#### Scenario: Borrow existing inputs

- **WHEN** two producer images remain registered
- **THEN** count neither input twice and account for the dedicated midpoint separately

#### Scenario: Drain

- **WHEN** the final pair retires
- **THEN** verify all tracked SDK allocations are returned and report unexplained costs
