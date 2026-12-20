# Spec Delta

## ADDED Requirements

### Requirement: Preserve recovery with confidence-bounded pruning

The optional synthetic host comparison SHALL pair full compensated scoring, existing extrema-first scoring and confidence-bounded extrema-first scoring with identical Half Search local motion. Both progressive paths MUST match full reliability, accepted displacement, exposure and cost, every reconstruction route and every RGB byte. S denotes the full number of RGB channel samples per shift.

#### Scenario: A late winner meets the exact margin
- **WHEN** a first complete cost of 12S precedes a rival with lower bound 11S and a late winner costing 9S, with all other costs above 12S
- **THEN** the bounded search may discard the rival at equality and accepts the same late winner as full scoring

#### Scenario: A rival prevents recovery by one unit
- **WHEN** the same rival instead finishes at 11S minus one with the winner still at 9S
- **THEN** the bounded search rejects global recovery and changed pixels without trusted local motion repeat A

#### Scenario: Zero cost remains possible
- **WHEN** an expensive pilot leader precedes an exact match and another shift still has zero lower bound
- **THEN** the comparison distinguishes a unique exact match from duplicate zeros before permitting recovery

#### Scenario: Prediction remains independent
- **WHEN** the control table, midpoint or labels change while endpoints and timestamps stay fixed
- **THEN** candidate ordering, pruning, work counts and predictions remain identical

### Requirement: Report the effect of the confidence bound

The comparison SHALL distinguish observed partial-search diagnostics from exact full scores, report work and parity per pair, and separate the frozen corpus from adversarial controls. The 30% comparison target SHALL never terminate an unresolved search.

#### Scenario: Repeatable paired evidence
- **WHEN** routine and separately selected 720p comparisons run twice
- **THEN** reports match for 46 frozen pairs at each of 127×73, 320×180 and 1280×720
- **AND** each identifies additional pruning, phase depth, comparison and traffic differences against extrema-first and the signed margin against the target

#### Scenario: A positive tie exhausts the search
- **WHEN** every shift costs 9S on a uniform color pair
- **THEN** both progressive paths report the pilot plus all 289 complete traversals, reject recovery and expose the budget excess separately from the frozen results

#### Scenario: Invalid comparison
- **WHEN** an invalid layout, storage range, timestamp or incompatible option is supplied
- **THEN** the comparison fails with a diagnostic before writing predictions or printing scores
