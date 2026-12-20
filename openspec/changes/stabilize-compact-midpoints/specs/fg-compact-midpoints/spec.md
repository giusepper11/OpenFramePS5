# Spec Delta

## Purpose
Stabilize generated Compact frames in areas such as floor shadows while preserving sharp real endpoints.

## ADDED Requirements

### Requirement: Endpoint-guided midpoint presentation
The guarded profile SHALL bound correction of a generated frame using the neighboring real frames during presentation and preserve real output, HUD and temporal history.

#### Scenario: Alternating real and generated images
- **WHEN** a valid midpoint contains a local intensity excursion between similar real endpoints
- **THEN** attenuate the excursion before HUD composition and retain the real frames as the only history

#### Scenario: Reset or missing history
- **WHEN** playback starts or a cut invalidates history
- **THEN** display the real endpoint alone without accessing stale midpoint history

#### Scenario: Guard disabled
- **WHEN** the viewer is built without midpoint stabilization
- **THEN** retain the selected profile's existing presentation behavior

### Requirement: Bounded UHD evaluation
The profile SHALL enforce a 268435456-byte owned allocation ceiling and target 60 displayed FPS at 3840×2160.

#### Scenario: Complete hardware replay
- **WHEN** all four Hangar lighting modes complete on PS5
- **THEN** report displayed rates, GPU cost, peak owned bytes and separate imported bytes
- **AND** compare shadow stability and edge sharpness using matched real and generated captures

#### Scenario: Invalid comparison data
- **WHEN** a required image is missing or its dimensions differ
- **THEN** reject the incomplete comparison and identify the missing or invalid evidence
