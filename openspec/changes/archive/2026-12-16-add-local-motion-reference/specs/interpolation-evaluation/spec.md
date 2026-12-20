# Interpolation Evaluation Delta

## ADDED Requirements

### Requirement: Select a compatible comparison protocol

The laboratory SHALL retain protocol 1 by default, including its existing
CSV and image names and bytes. With `--protocol 2` it SHALL compare
`local` alongside `repeat`, `blend` and `motion` on the six original
scenes followed by `split` and `occluder`. Protocol 2 SHALL identify
itself in every row and use distinct export names.

#### Scenario: Existing automation

- **WHEN** the executable is run with no arguments or only a valid dump option
- **THEN** its normalized CSV still has 112 data rows and a requested export still has the same 153 images

#### Scenario: Opt-in comparison

- **WHEN** protocol 2 runs twice on the host
- **THEN** both reports match with 23 eligible pairs, 92 predictions and one unscored reset at cut target 3
- **AND** the original three methods yield the same pixels and common region scores as protocol 1 on the original pairs

#### Scenario: Invalid selection

- **WHEN** a protocol value is absent, unsupported or specified twice
- **THEN** the command fails with a diagnostic before emitting a report or writing images

### Requirement: Estimate a local midpoint from color alone

The local reference SHALL reconstruct the midpoint deterministically from
the two real RGB8 inputs and timing alone. It SHALL leave inputs untouched
and reject invalid image layouts, invalid times or insufficient workspace
before changing output. Predictions and decisions SHALL be independent of
scene identity, evaluation masks, reference pixels and call history.

#### Scenario: Endpoint isolation

- **WHEN** an identical pair is evaluated after unrelated pairs with the reference and scoring masks changed
- **THEN** the local prediction and pixel decisions match the first evaluation byte for byte

#### Scenario: Invalid storage or timing

- **WHEN** the pair has incompatible extents, an unsupported format, a short stride or buffer, insufficient workspace or no representable midpoint
- **THEN** the local reference returns failure and leaves the prediction and decisions unchanged

#### Scenario: Exact controls

- **WHEN** the local method predicts each static, horizontal, vertical and diagonal target
- **THEN** every static pixel and every translation pixel inside the four-pixel margin matches the withheld image exactly

### Requirement: Preserve stationary detail and measure nearby damage

Protocol 2 SHALL score the fixed reticle and the two-pixel neighborhood
around it separately for every method. The neighborhood SHALL contain all
non-reticle pixels within Chebyshev distance two of the reticle. The local
method SHALL preserve identical endpoint colors at their original locations.

#### Scenario: Reticle against a moving background

- **WHEN** the three HUD targets are evaluated
- **THEN** the local method has zero error on all 44 reticle pixels per target
- **AND** on each target the local method has lower absolute error sum than global motion in both the 112-pixel neighborhood and the full frame

#### Scenario: Stationary detail away from the center

- **WHEN** a nonwhite stationary pattern is placed off center over translating content in a control pair
- **THEN** the local method preserves every unchanged pattern pixel without receiving its location

### Requirement: Evaluate independent motion and partial visibility

The laboratory SHALL measure both halves of the split scene independently
inside the four-pixel margin. In the occluder scene it SHALL score the
midpoint foreground and two disjoint background strips visible in only
one endpoint. Every method SHALL include these pixels in full-frame
metrics regardless of its decisions.

#### Scenario: Opposite translations

- **WHEN** the upper and lower textures move in opposite horizontal directions
- **THEN** each local prediction has zero squared error in both interior halves while the global method has nonzero squared error in at least one half

#### Scenario: Moving opaque rectangle

- **WHEN** the foreground moves across the background
- **THEN** each method reports separate errors for 256 foreground pixels, 64 A-only background pixels and 64 B-only background pixels on every target

### Requirement: Account for every local sampling decision

For every local prediction the laboratory SHALL distinguish stationary,
matched, A-only, B-only and fallback decisions. Each output pixel SHALL
contribute to exactly one count. A pixel with no supported estimate SHALL
repeat the unwarped previous pixel and remain scored. The optional export
SHALL include a lossless decision map for every local prediction.

#### Scenario: Unsupported change

- **WHEN** every pixel changes from solid black to solid white
- **THEN** all 3072 pixels repeat black as fallback and none are reported as a match

#### Scenario: Auditable export

- **WHEN** protocol 2 runs with and without image export
- **THEN** the reports are identical and each exported decision map reproduces its five full-frame counts totaling 3072
- **AND** no decision map, prediction or score is generated across the marked cut
