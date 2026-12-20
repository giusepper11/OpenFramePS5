## Purpose
Allow independent adapters to supply visibility data and present generated images through the experimental RADV backend.

## ADDED Requirements

### Requirement: Reactive and layered motion inputs
The backend SHALL consume supplied reactive and composition masks and distinguish foreground and background for motion reconstruction.

#### Scenario: Moving transparent foreground
- **WHEN** a nearer translucent surface exposes a moving rear layer
- **THEN** the reconstruction can use both layers and the viewer records a matched untreated midpoint

#### Scenario: Missing masks
- **WHEN** an adapter provides no masks
- **THEN** temporal processing uses zero masks

### Requirement: GPU presentation
The backend SHALL support direct GPU output to compatible UHD SDR VideoOut slots with a verified CPU fallback.

#### Scenario: Timed FG presentation
- **WHEN** direct output is available
- **THEN** the GPU writes the real and generated frames without CPU tiling and the viewer confirms their flip order

#### Scenario: Unsupported import
- **WHEN** the registered memory cannot be imported
- **THEN** the viewer reports fallback and retains CPU presentation
