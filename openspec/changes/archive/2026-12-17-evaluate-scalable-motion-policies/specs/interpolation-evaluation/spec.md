# Spec Delta

## ADDED Requirements

### Requirement: Isolate support restrictions on confidence inheritance

The optional synthetic comparison SHALL evaluate three restrictions on corrected inheritance with the same shared seed, refinement, veto and full-size global estimate. Predictions SHALL depend only on endpoints and timing.

#### Scenario: No independent support
- **WHEN** corrected would inherit and the output block contributes no common coarse position
- **THEN** A and C withhold inheritance while B keeps the corrected decision

#### Scenario: Strong independent disagreement
- **WHEN** corrected would inherit and the quadrant has a unique strong winner differing from the shared displacement
- **THEN** B and C withhold inheritance while A keeps the corrected decision

#### Scenario: Other evidence
- **WHEN** the nonempty quadrant agrees, ties or disagrees without strong confidence, or corrected would not inherit
- **THEN** all three preserve the corrected decision

#### Scenario: Recovery
- **WHEN** a restriction removes inheritance
- **THEN** the original refined confidence applies and changed pixels without usable local motion use reliable global recovery or repeat A if recovery fails

### Requirement: Compare global search scales independently

The comparison SHALL pair full and half-resolution global scoring for half search, original, corrected, veto-only and policies A, B and C. It SHALL preserve each method's local field and report global displacement in output pixels, exposure, reliability, support, ties and sampling counts.

#### Scenario: Reduced scoring
- **WHEN** both reduced axes exceed eight pixels
- **THEN** the 289 signed shifts use the reduced four-pixel interior, existing exposure correction, tie order and confidence thresholds with actual sample counts
- **AND** only the displacement components double before full-size reconstruction

#### Scenario: Empty reduced interior
- **WHEN** a valid full-size pair has no reduced common global positions
- **THEN** the reduced estimate is unavailable and changed pixels without usable local motion repeat A

#### Scenario: Paired quality
- **WHEN** routine and explicit 720p suites run on the same synthetic targets
- **THEN** the report identifies all 48 parallax cases and gives per-target RGB SAE and signed differences by layer, including gains, losses and equal pixels
- **AND** layer totals reconcile to frames and all sampling decisions count, including fallback
- **AND** HUD, ring and both one-sided strips are scored separately on their corresponding targets

#### Scenario: Reproduction and compatibility
- **WHEN** the experiment is repeated with identical inputs
- **THEN** results match and existing default reports, diagnostic results and six crop selections remain unchanged

#### Scenario: Invalid request
- **WHEN** an unknown option accompanies the experiment or a pair has invalid storage or timing
- **THEN** the runner reports an error before emitting scores for the invalid request
