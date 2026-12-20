## ADDED Requirements
### Requirement: Presentation interoperability
The SDK SHALL expose pending resolved views and support optional foreground layer correction using borrowed depth.
#### Scenario: Real endpoints
- **WHEN** a host records an endpoint and requests the pending views
- **THEN** it can consume current color and only receives a previous view for a valid pair, until completion
#### Scenario: Layered correction
- **WHEN** the host selects layered correction with borrowed depth
- **THEN** the SDK accounts for both layer maps and rejects missing layer inputs
### Requirement: Profile 20
The viewers SHALL schedule their own processing and display and report comparable measurements.
#### Scenario: UHD comparison
- **WHEN** the benchmark completes
- **THEN** it reports owned and host costs, confirmed cadence and GPU intervals separately
