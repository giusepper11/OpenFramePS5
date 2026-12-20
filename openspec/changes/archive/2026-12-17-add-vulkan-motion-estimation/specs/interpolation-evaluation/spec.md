# Spec Delta

## ADDED Requirements

### Requirement: Match Hybrid local block motion in Vulkan

The offscreen Vulkan motion test SHALL estimate motion for every 8×8 block
of a synthetic 64×48 RGB8 pair. Each block SHALL match the Hybrid CPU
reference's signed A-to-B displacement, best and runner-up RGB absolute
costs, cost gap, count of best-cost candidates, and strong, weak, or
ambiguous confidence. The search SHALL use only the two real endpoints
and their layouts.

#### Scenario: Signed shifts and common support

- **WHEN** signed translations with odd components are scored, including in edge and corner blocks
- **THEN** all 48 block records match the CPU exactly, using the same support for every candidate within each block and mathematical floor for negative half shifts

#### Scenario: All block candidates tied

- **WHEN** all 289 candidates tie on a block of a uniform pair
- **THEN** the block reports the first displacement `(-8, -8)` in ascending `dy`, then `dx` order, a runner-up equal to the best cost, 289 best-cost candidates, and ambiguous confidence

#### Scenario: Block confidence thresholds

- **WHEN** synthetic controls exercise the CPU gap and residual thresholds
- **THEN** a gap below two per channel sample is ambiguous, a qualifying gap with cost at most six per channel sample is strong, and a qualifying gap above that cost is weak

### Requirement: Match Hybrid compensated global displacement in Vulkan

The offscreen Vulkan motion test SHALL match the Hybrid CPU reference's
signed exposure and integer compensated cost for each of 289 global
displacements. Its global summary SHALL match the CPU's winner, runner-up
cost, gap, count of best-cost candidates and reliability flag. The scores
SHALL use the two endpoints on the common four-pixel interior.

#### Scenario: Exposure and residual

- **WHEN** a candidate has distinct middle values in its signed B-minus-A channel differences
- **THEN** its exposure is the lower median and its cost is the sum of absolute deviations from that median

#### Scenario: Signed exposure on lighting pairs

- **WHEN** the lighting pairs and a reversed lighting pair are scored
- **THEN** each candidate's signed exposure and cost match the CPU reference

#### Scenario: Tied global minimum

- **WHEN** several candidates have the same minimum cost
- **THEN** the first in ascending `dy`, then `dx` order wins, every tied candidate is counted, and the equal-cost runner-up gives zero gap and false reliability

#### Scenario: Unique exact global match

- **WHEN** a unique zero-cost candidate has a positive gap below two per channel sample
- **THEN** the result is reliable, as in the Hybrid CPU reference

### Requirement: Compare Vulkan motion on identical synthetic pairs

The opt-in Vulkan motion test SHALL compare integer fields exactly against
the Hybrid CPU estimators on the same 50 eligible synthetic protocol 5
pairs, omitting the marked cut and reporting separate counts for focused
controls. The estimates SHALL be independent of prior pairs and outputs.

#### Scenario: Protocol 5 and repeated submissions

- **WHEN** both estimators receive the same endpoint bytes for each eligible protocol 5 pair and a pair is repeated after an unrelated submission
- **THEN** the test compares 48 block records, 289 global candidates and one global summary per eligible pair, reports one skipped cut, and confirms identical motion records on the repeated submission

#### Scenario: Padded input

- **WHEN** a 64×48 motion control uses distinct valid endpoint strides and output guards
- **THEN** its active records match the tightly packed CPU reference and all output guard words retain their sentinels

#### Scenario: Invalid motion layout

- **WHEN** the extent is unsupported, a stride is short, or a declared input or output range is insufficient
- **THEN** the test rejects the input before dispatch and leaves output sentinels intact

### Requirement: Validate Vulkan motion synchronization on both host devices

The motion test SHALL run with Khronos synchronization validation enabled
on Mesa Lavapipe and an NVIDIA GeForce RTX 3080. Each run SHALL identify the
device, driver, validation status, and synthetic comparison counts. Device
or validation setup failure, execution failure, a validation error, or a
parity mismatch SHALL fail the test with a diagnostic.

#### Scenario: Validated motion chain

- **WHEN** the full motion suite runs on each required device with synchronization validation enabled
- **THEN** the upload, estimation, reduction, and readback complete with zero validation errors and exact CPU parity

#### Scenario: Injected motion mismatch

- **WHEN** a CPU-expected motion field is deliberately changed
- **THEN** the motion runner exits nonzero and identifies the first differing pass, pair, block coordinate or candidate displacement where applicable, field, and expected and actual values
