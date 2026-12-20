# Spec Delta

## Purpose
Exercise the 4K presentation path with independently moving objects and measure the effect on real frame latency.

## ADDED Requirements

### Requirement: Moving foreground
The viewer SHALL render opaque objects with depth and object motion in the 4K test.

#### Scenario: Stationary camera
- **WHEN** the objects move across a stationary scene
- **THEN** visible object pixels have their own velocity and the stationary background retains zero camera velocity

#### Scenario: Intermediate pose
- **WHEN** the automatic motion tests run
- **THEN** sets 501 through 506 include real endpoints, FG output and a native intermediate reference with the same object trajectory

### Requirement: Paced sample and presentation
The viewer SHALL schedule work against the display clock while preserving explicit tag confirmation and separate real and generated counts.

#### Scenario: Cut under FG
- **WHEN** the tour advances to another viewpoint
- **THEN** it resets history without interpolation across the cut and records the first subsequent midpoint interval

#### Scenario: Paired measurement
- **WHEN** both tours finish
- **THEN** report real sample latency and interval distributions for both modes including any missed targets
