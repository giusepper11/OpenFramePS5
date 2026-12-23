## ADDED Requirements

### Requirement: Validate cooperating GPU production

Lab 79 SHALL compare real-only and X2 presentation using the same two producer images and display configuration.

#### Scenario: Acquisition

- **WHEN** generation is off and the source is enabled
- **THEN** verify consecutive frame markers and balanced leases without additional GPU storage

#### Scenario: Midpoint

- **WHEN** a pair completes offscreen
- **THEN** check sequence, color patches and changing image samples before enabling X2

#### Scenario: Sustained display

- **WHEN** the short windows succeed
- **THEN** collect 9000 intervals per real stream, report missed deadlines and distinguish renderer time from generation

#### Scenario: Recovery

- **WHEN** readiness is delayed or a pair is abandoned
- **THEN** keep real presentation and restart without stale history
