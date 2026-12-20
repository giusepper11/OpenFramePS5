# Spec Delta

## ADDED Requirements

### Requirement: Measure the effect of sharing coarse motion on background error

The optional synthetic CPU report SHALL compare shared coarse motion with a replay restricted to each output block's own coarse samples. Both runs SHALL use identical endpoints, coarse candidate displacements, refinement and confidence rules, full-size global scoring and reconstruction. Only scoring may use scene labels, layer masks or withheld reference pixels.

#### Scenario: Shared evidence and endpoint coverage

- **WHEN** a full or clipped 16×16 group is inspected
- **THEN** its active 8×8 output blocks account for all common coarse positions exactly once and their RGB absolute difference sums reproduce every shared candidate cost
- **AND** the trace identifies group and block origins, shared and independent winners, support, confidence and each block's contribution to the winning margin
- **AND** it distinguishes midpoint composition from foreground, background and mixed source footprints in each endpoint for the shared winner

#### Scenario: Weak evidence at a boundary

- **WHEN** a block has no common coarse samples or several equal minima
- **THEN** the report records absent support or a tie separately from unique agreement and unique disagreement
- **AND** the replay uses the existing ambiguous search behavior and counts any global rescue or repeat-A fallback in the score

#### Scenario: Paired background accounting

- **WHEN** the 48 native and mirrored parallax cases run across 127×73, 320×180 and separately selected 1280×720
- **THEN** each target reports replay minus shared RGB SAE by layer, block composition and evidence category, with gains and losses separate
- **AND** pixel counts and errors reconcile with direct layer and frame scores for each run
- **AND** the six existing crop selections and the four inherited blocks of native 64×48 target 5 link both coarse estimates to refinement, inheritance, sampling and signed layer errors

#### Scenario: Reproducible reports

- **WHEN** the report runs twice on identical fixtures
- **THEN** the diagnostic rows match and existing scores and crop selections remain unchanged

#### Scenario: Invalid diagnostic invocation

- **WHEN** the diagnostic is combined with an unknown option
- **THEN** the command exits nonzero with a usage diagnostic before emitting scores
