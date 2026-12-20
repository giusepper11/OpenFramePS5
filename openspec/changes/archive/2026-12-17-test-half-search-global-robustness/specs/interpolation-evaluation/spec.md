# Spec Delta

## ADDED Requirements

### Requirement: Stress global recovery with fixed Half Search motion

The optional synthetic CPU experiment SHALL compare full and reduced global scoring with identical Half Search local estimates, endpoints, timing and reconstruction rules. Only scoring may use the known displacement, exposure, texture labels and withheld midpoint.

#### Scenario: Signed odd motion
- **WHEN** odd horizontal, vertical and diagonal endpoint translations and matched even controls run
- **THEN** the report shows the intended displacement and both estimates in original pixel units, including signed component errors
- **AND** the reference represents half the intended displacement without rounding it to a whole pixel

#### Scenario: Exposure variation
- **WHEN** the same motion runs at zero, positive and negative additive exposure changes
- **THEN** both paths report estimated exposure in RGB units and score one-sided samples separately from bilateral samples
- **AND** clipped intensity cases remain identifiable separately from unsaturated controls

#### Scenario: Aliasing
- **WHEN** high-frequency textures run at different phases relative to the reduction grid
- **THEN** each phase reports support, minimum multiplicity, reliability and the selected displacement at both scales
- **AND** a tied global minimum cannot rescue a changed pixel without trusted local motion

#### Scenario: Global recovery and fallback
- **WHEN** a changed pixel has no trusted local motion
- **THEN** each path uses its own reliable global estimate if a footprint is available and otherwise repeats A
- **AND** stationary and locally reconstructed pixels retain identical RGB and decisions across the two paths

### Requirement: Account for paired stress results

The synthetic report SHALL identify every case and reconcile reduced minus full RGB SAE with per-pixel changes and sampling transitions. Existing reports and crop selection SHALL remain reproducible.

#### Scenario: Complete paired run
- **WHEN** routine or separately selected 720p cases run
- **THEN** each case reports both frame scores, gains, losses, equal-error pixels and changed RGB pixels
- **AND** disjoint border and interior totals and sampling transition counts each reconcile to the frame, including fallback

#### Scenario: Repeated runs
- **WHEN** identical valid cases run twice
- **THEN** reports match exactly

#### Scenario: Invalid request
- **WHEN** the stress option is combined with an unknown option
- **THEN** the runner exits nonzero with a usage diagnostic before emitting scores
