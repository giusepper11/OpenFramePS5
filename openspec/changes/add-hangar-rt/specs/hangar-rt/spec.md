## ADDED Requirements

### Requirement: Independent hybrid workload
The viewer SHALL use an independent title and check ray query support before rendering.

#### Scenario: Missing features
- **WHEN** the driver lacks ray queries
- **THEN** initialization reports the failure without labeling raster frames as RT

### Requirement: Comparable output
The viewer SHALL compare four lighting profiles at 1080p with UHD output using OpenFrame.

#### Scenario: Automatic run
- **WHEN** the tour runs with FSR and FG
- **THEN** it replays identical motion per profile and records real and generated presentations separately
