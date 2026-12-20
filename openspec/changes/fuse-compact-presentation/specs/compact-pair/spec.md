# Spec Delta
## Purpose
Reduce duplicate work during guarded Compact scanout.
## ADDED Requirements
### Requirement: Paired presentation
The opt-in presenter SHALL preserve frame ordering, guard behavior and HUD while reusing the current real endpoint.
#### Scenario: Valid midpoint
- **WHEN** two free slots are supplied for a pair
- **THEN** one dispatch writes the midpoint and real frame to consecutive slots including wraparound and reports their combined cost
#### Scenario: Reset
- **WHEN** no midpoint is available
- **THEN** only the selected real slot is written
#### Scenario: Console validation
- **WHEN** Hangar runs the four UHD modes
- **THEN** verify the 256 MiB owned budget and compare display rates, GPU timing and captures against the preceding build
