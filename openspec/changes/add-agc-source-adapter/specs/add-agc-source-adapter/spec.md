## ADDED Requirements

### Requirement: Connect the completed source to AGC

The adapter SHALL coordinate both histories for one 1080p SDR Flow 33 view. It SHALL retain uncertain mappings until process teardown.

#### Scenario: Consecutive offers

- **WHEN** A100, B101, A102 and B103 complete in order
- **THEN** warm up once, submit four inputs and generate three midpoints, retaining only B103

#### Scenario: Readiness and display retirement

- **WHEN** a consecutive input is pending or an open pair awaits midpoint retirement
- **THEN** keep leases unchanged and do not submit again

#### Scenario: Discontinuity

- **WHEN** a gap, cut or mid-pair reset occurs
- **THEN** clear native history before releasing either source lease

#### Scenario: Fault

- **WHEN** a submission or generation fails
- **THEN** withhold the midpoint, drain before release, restart on bypass and quarantine IN_FLIGHT
