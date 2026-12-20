# Spec Delta

## ADDED Requirements

### Requirement: Verify sparse global recovery against full scoring

The optional synthetic CPU comparison SHALL evaluate all 289 original shifts on common sparse positions and compare direct sparse and certified estimates with full scoring. The certified path SHALL use only endpoint evidence and at most twelve full candidate evaluations. Every accepted estimate MUST match a reliable full winner in displacement, exposure and winning cost.

#### Scenario: Reliable odd displacement
- **WHEN** sparse evidence and complete finalist scores prove the full confidence rule for an odd translation
- **THEN** the certified path uses that original-pixel displacement and its full-support exposure for eligible recovery
- **AND** stationary and trusted local results remain unchanged across methods

#### Scenario: An omitted competitor could tie
- **WHEN** a fully scored candidate has zero cost and an unevaluated candidate still has a zero lower bound at the comparison limit
- **THEN** the result is inconclusive unless ambiguity is already proven
- **AND** a changed pixel without trusted local motion repeats A

#### Scenario: Proven ambiguity
- **WHEN** two fully scored candidates have zero cost
- **THEN** the result is rejected as ambiguous and no global rescue occurs
- **AND** the report distinguishes observed ties and bounds from exact full-grid diagnostics

#### Scenario: Independent prediction
- **WHEN** the reference, labels or comparison oracle change while endpoints and timing remain fixed
- **THEN** sparse estimates, decisions and predictions remain identical

### Requirement: Account for sparse screening outcomes

The synthetic report SHALL distinguish accepted estimates, proven rejections and inconclusive searches. It SHALL show errors, global usage, missed and incorrect rescues, fallback and actual comparison counts per pair for direct and certified scoring against the full control.

#### Scenario: Identical colors conceal a missed rescue
- **WHEN** full scoring rescues a pixel and the candidate repeats A with identical RGB
- **THEN** the report counts the route change and missed rescue with zero RGB difference and zero error delta

#### Scenario: Repeated paired run
- **WHEN** identical routine runs compare the stress and layered fixtures twice
- **THEN** reports are identical and frame scores reconcile with disjoint region and transition totals
- **AND** selecting 720p separately uses the same case identities at the larger extent

#### Scenario: Invalid comparison
- **WHEN** storage, timing or the sampling budget is invalid
- **THEN** the comparison rejects the input before modifying outputs or emitting scores for it

#### Scenario: Unsupported option
- **WHEN** the sparse mode is combined with an unknown option
- **THEN** the runner reports usage and exits unsuccessfully before printing results
