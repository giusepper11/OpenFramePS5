# Spec Delta

## ADDED Requirements

### Requirement: Attribute inheritance effects by block composition

The optional synthetic CPU diagnostic SHALL partition each parallax target by midpoint block composition and inheritance action. For each layer it SHALL report active pixel counts, RGB SAE for corrected and veto-only predictions, and signed corrected minus veto-only SAE. Only scoring may use the midpoint mask or reference. Both predictions SHALL share full-size global scoring and differ in policy only by inheritance.

#### Scenario: Mixed and single-layer blocks

- **WHEN** the native and mirrored scaled parallax cases run at 127×73, 320×180 and separately selected 1280×720
- **THEN** each clipped 8×8 output block belongs to exactly one class of foreground only, background only or mixed according to its active pixels
- **AND** each target's partitions reconcile with its independent layer and frame totals, including unchanged pixels and empty classes
- **AND** gains and losses are reported separately before summing signed changes

#### Scenario: Trace a paired crop

- **WHEN** the diagnostic identifies the worst background block for each existing scaled crop
- **THEN** its extent, orientation, target, block and crop origins match the existing corrected versus original selection
- **AND** the report links support, displacement and confidence action to per-layer counts and signed error changes for each veto-only to corrected sampling transition, including stationary, local, global and fallback outcomes

#### Scenario: Original parallax control

- **WHEN** the diagnostic scores the native 64×48 pair (4,6) against target 5
- **THEN** it accounts for all four inherited rightmost blocks and reports the +8,306 full-frame SAE change against original separately from the veto-only comparison

#### Scenario: Invalid invocation

- **WHEN** the diagnostic is requested with an unknown option
- **THEN** the runner exits nonzero with a diagnostic and emits no scores
