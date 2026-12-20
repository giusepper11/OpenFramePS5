# Interpolation Evaluation Delta

## ADDED Requirements

### Requirement: Compare adaptive visibility on identical inputs

Protocol 3 SHALL add an `adaptive` midpoint to the four protocol 2 methods
on the same eight scenes, targets and regions. Earlier protocols SHALL
retain their outputs and the default SHALL remain protocol 1.

#### Scenario: Paired evaluation

- **WHEN** the lab runs with `--protocol 3`
- **THEN** it reports 115 predictions on 23 pairs, 335 scored rows and one unscored reset at cut target 3
- **AND** the four baseline reports agree with protocol 2 apart from the version

#### Scenario: Unsupported protocol

- **WHEN** a protocol is missing its value, repeated or unsupported
- **THEN** the lab fails with a diagnostic before emitting CSV or images

### Requirement: Select visible samples at moving boundaries

The adaptive method SHALL use only the two color inputs, geometry and
timing. It SHALL preserve all non-fallback local pixels and decisions.
For unsupported pixels it SHALL select a motion-compensated sample from
A or B only with unambiguous visibility evidence. Unresolved pixels SHALL
retain the original fallback and remain in all applicable scores.

#### Scenario: Occlusion and disocclusion

- **WHEN** each occluder midpoint is reconstructed
- **THEN** adaptive reconstruction selects A on the 64 visible_a pixels and B on the 64 visible_b pixels and reduces absolute error in each strip relative to local
- **AND** the foreground remains exact and full-frame squared error falls

#### Scenario: Reverse playback

- **WHEN** the occluder endpoint images exchange places with increasing timestamps
- **THEN** the same background strips exchange source labels and retain their reconstructed colors

#### Scenario: Missing evidence

- **WHEN** both endpoints are uniform and change from black to white
- **THEN** all 3072 adaptive pixels repeat A as fallback

#### Scenario: Independence and invalid calls

- **WHEN** unrelated calls precede an identical input pair
- **THEN** the adaptive output and decisions remain identical and the input bytes are unchanged
- **AND** invalid input dimensions or non-increasing times cause failure without changing output or decisions

### Requirement: Audit both visibility decisions

Protocol 3 SHALL export lossless images under a distinct `v3_` prefix
and report independent stationary, matched, A-only, B-only and fallback
counts on the local and adaptive full-frame rows.

#### Scenario: Inspect paired maps

- **WHEN** export is enabled
- **THEN** the 345 images include both decision maps, all predictions and absolute RGB errors on every scored pair with no images for the reset
- **AND** each map reproduces the five counts totaling 3072 and the CSV matches a run without export

#### Scenario: Unwritable destination

- **WHEN** the lab cannot write a requested image
- **THEN** it exits with failure and identifies the export error
