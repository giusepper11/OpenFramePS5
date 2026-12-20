# Spec Delta

## ADDED Requirements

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
