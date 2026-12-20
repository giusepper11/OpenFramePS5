# Spec Delta

## ADDED Requirements

### Requirement: Preserve full global recovery under progressive scoring

The optional synthetic host comparison SHALL preserve full global reliability and every reliable winner's displacement, exposure and cost for both uniform and extrema-first scheduling. Predictions SHALL use only endpoint evidence and fixed Half Search local motion. Unresolved decisions MUST continue to proof or full evaluation regardless of the comparison target.

#### Scenario: Late reliable winner
- **WHEN** a reliable shift appears after twelve complete rivals and the pair exceeds its comparison target
- **THEN** the progressive result still selects the full winner and reports the excess
- **AND** no pixel falls back solely because of the overrun

#### Scenario: Ambiguous periodic input
- **WHEN** two complete shifts have zero cost
- **THEN** global motion is rejected and changed pixels without trusted local support repeat A
- **AND** partial evidence is distinguished from exact full second cost and tie count

#### Scenario: Unique zero on isolated detail
- **WHEN** a translated marker gives one exact match and a positive second cost below the ordinary confidence gap
- **THEN** both schedules recover the full shift even when their initial samples miss the marker

#### Scenario: Independent evaluation
- **WHEN** the oracle table, labels or withheld reference change with fixed endpoints and timing
- **THEN** scheduling, work counts, recovery decisions and predicted bytes remain identical

### Requirement: Audit progressive scoring per pair

The synthetic comparison SHALL report per-pair comparisons, decision mismatches, incorrect and missed rescues, fallback transitions, changed RGB pixels and regional and frame RGB absolute error against the same reference. Each progressive schedule MUST match every control pixel's route and RGB.

#### Scenario: Unchanged color masks a route difference
- **WHEN** an audit control substitutes repeat A for a global rescue of identical color
- **THEN** it records a missed rescue and fails route parity even with zero changed bytes and unchanged error

#### Scenario: Repeated suite
- **WHEN** the routine 127×73 and 320×180 suites and separately selected 1280×720 suite run twice
- **THEN** each extent yields identical reports for 16 stress, 24 layer and six focused pairs per schedule
- **AND** disjoint regional and transition counts reconcile with frame totals and prior modes retain their outputs

#### Scenario: Invalid comparison
- **WHEN** storage, layout, timing or options are invalid
- **THEN** the comparison fails with a diagnostic before modifying prediction buffers or emitting scores
