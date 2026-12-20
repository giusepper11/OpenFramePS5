# fsr31-integration Specification

## Purpose

Let PS5 game adapters use a common SDK for classic FSR 3.1 temporal upscaling and Frame Generation while retaining control of game resources.

## Requirements

### Requirement: Select RADV synchronization independently of shader target

The experimental PS5 RADV backend SHALL target Vulkan 1.4 with Vulkan 1.2 shaders. It SHALL enable and use Synchronization2 when supported and preserve equivalent ordering on the legacy path.

#### Scenario: Synchronization2 available
- **WHEN** the enabled device exposes both barrier and submission commands through core Vulkan or the KHR extension
- **THEN** the probe uses the matching Synchronization2 commands and reports the path and completion

#### Scenario: Synchronization2 unavailable
- **WHEN** the feature or either command is unavailable on an otherwise capable device
- **THEN** the probe uses legacy synchronization and requires the same completed readback without changing shader permutations

### Requirement: Reproduce the classic host reference

The optional reference SHALL generate reproducible HLSL permutations from audited inputs and execute classic passes on Vulkan independently of the installed C library.

#### Scenario: Rebuild shaders
- **WHEN** two clean runs use identical sources, compiler and permutation settings
- **THEN** the module hashes and reflected bindings match and invalid inputs fail before use

#### Scenario: Compare synthetic Vulkan output
- **WHEN** a captured pass differs in identity, dimensions, ordering, reset or unmasked values beyond its frozen tolerance
- **THEN** comparison fails and identifies the affected pass without claiming console support

#### Scenario: Validate scene detection history
- **WHEN** optical flow updates the nine filtered scene histograms
- **THEN** each 256-bin histogram contains positive finite probabilities summing to one within 0.000001, and comparison rejects any different packed score, history bit or completion counter

### Requirement: Expose a reusable adapter interface

The SDK SHALL expose a versioned C interface usable from C++ for capability discovery, per-view context creation, submission, reset, completion and destruction. It SHALL report available modes, effect revisions and unsupported prerequisites independently of the v1 frame planner.

#### Scenario: External adapter
- **WHEN** a developer builds the supplied adapter template against the installed SDK
- **THEN** it uses public headers and targets without game-specific changes to the SDK or dependencies on the quality lab

#### Scenario: No native execution support
- **WHEN** an adapter queries a build without a usable native backend
- **THEN** it reports native effects unavailable even when the planner selects color, depth and motion

### Requirement: Validate game inputs before dispatch

The SDK SHALL validate descriptor version and size, view identity, resources, extents, formats, timing, depth and camera conventions, motion scale, jitter, exposure and synchronization metadata required by the selected mode. Invalid submissions MUST identify the cause before recording work, writing outputs or advancing history.

#### Scenario: Missing temporal data
- **WHEN** a game requests either temporal effect with only a color image or without usable depth or motion vectors
- **THEN** the adapter receives the missing prerequisite and retains the original real frame for presentation

#### Scenario: Incompatible descriptors
- **WHEN** a descriptor is truncated, has an unknown version, mixes views, declares inconsistent dimensions or supplies a non-increasing timestamp without a reset
- **THEN** the submission fails without changing output or committed history

#### Scenario: Unavailable mode
- **WHEN** the requested combination lacks a required format, backend feature or presentation facility
- **THEN** the SDK reports the unsupported requirement without silently selecting another effect

### Requirement: Execute classic FSR modes independently

The PS5 backend SHALL execute the identified AMD FSR 3.1 effects for each supported mode. The adapter MUST be able to select bypass, temporal upscaling, Native AA, standalone Frame Generation or combined processing and distinguish real and generated output.

#### Scenario: Upscaling alone
- **WHEN** an adapter submits valid lower-resolution inputs with only upscaling enabled
- **THEN** the SDK produces one temporally reconstructed real image at the requested display extent without interpolation

#### Scenario: Native AA
- **WHEN** Native AA is selected with equal render and display extents
- **THEN** the SDK applies temporal reconstruction at native resolution without adding a presentation

#### Scenario: Independent Frame Generation
- **WHEN** two eligible real display images from the game or an external upscaler arrive with compatible render data and sufficient time
- **THEN** AMD optical flow and interpolation produce one intermediate image without invoking the SDK upscaler

#### Scenario: Combined processing
- **WHEN** the adapter enables both effects for an eligible pair with sufficient time
- **THEN** the SDK upscales each real input once and interpolates between the reconstructed real images
- **AND** generated images never become real history inputs

#### Scenario: Bypass
- **WHEN** the adapter disables both effects
- **THEN** the original presentation path remains in control without effect dispatch or temporal input requirements

### Requirement: Protect history and resource lifetimes

The SDK SHALL isolate each view's history, wait for input readiness and expose completion for every borrowed resource through its last use. The adapter retains ownership. The SDK MUST release its own allocations safely on teardown or failure.

#### Scenario: Discontinuous input
- **WHEN** a view starts, resets after a cut, changes extent or switches modes
- **THEN** it uses only the current real frame until a compatible pair exists and leaves other views unaffected

#### Scenario: Outstanding work
- **WHEN** an adapter requests reuse or destruction while submitted resources are still being read or displayed
- **THEN** the SDK reports pending work or waits for completion before signaling safe reuse and never frees adapter resources

### Requirement: Coordinate presentation with the game

The SDK SHALL schedule generated frames between real frames, expose presentation outcomes separately from submission, and support an explicit UI composition policy. A missed interpolation deadline or failed effect MUST preserve a real-frame path and suppress stale generated output.

#### Scenario: Bounded presentation and retirement
- **WHEN** a game schedules consecutive real frames with an eligible generated image
- **THEN** the SDK offers the intermediate at the midpoint of the display targets before the current real frame
- **AND** it distinguishes queue acceptance from confirmed presentation and retains one job per view until GPU and display uses retire

#### Scenario: Discontinuous real sequence
- **WHEN** the adapter resets, skips a real ID or switches modes
- **THEN** the next accepted real frame starts a new pair without an intermediate

#### Scenario: Separate HUD
- **WHEN** an adapter supplies scene images without UI and a separate overlay for a successful pair
- **THEN** the HUD appears once on each presented image and stays outside scene interpolation

#### Scenario: Late or failed work
- **WHEN** interpolation misses its slot or an effect fails after submission
- **THEN** the SDK reports the reason, discards the affected generated presentation and allows the next valid real image in order
- **AND** incomplete results cannot contaminate subsequent history

#### Scenario: Real deadline with pending effect work
- **WHEN** the GPU is still busy at the real target
- **THEN** the SDK requests the game's original frame once and discards late output while retaining outstanding resources

#### Scenario: External game replay
- **WHEN** an independent game builds against the installed optional RADV archive
- **THEN** the game can replay the same controls in bypass, Native AA, upscale, external FG and combined modes through public declarations
- **AND** the FP32 profile requires consistent RGBA32F color and output, R32F depth and RG32F motion

### Requirement: Qualify native support per configuration

The distribution SHALL document tested modes by SDK revision, adapter and game build, console model and display configuration. It MUST distinguish synthetic host checks, native rendering and measured presentation.

#### Scenario: Native presentation evidence
- **WHEN** the synthetic console adapter presents real and generated images across resets and mode switches
- **THEN** it correlates displayed flip identifiers with scheduled slots, checks HUD placement in the selected buffers and reports queue depth, missed slots and fallback
- **AND** it checks pending display ownership and overlap with GPU work separately from offscreen parity

#### Scenario: Measured game configuration
- **WHEN** a local homebrew game is evaluated against real-only playback
- **THEN** the report identifies the build, rendering profile, pacing policy, measured interval and latency boundaries, GPU timestamps, tracked memory, image checks and missed slots
- **AND** observations for that replay do not qualify other games, interactive latency or untested hardware

#### Scenario: Insufficient evidence
- **WHEN** a mode only passes host tests or offscreen rendering
- **THEN** the support matrix leaves native playback unverified for that mode

#### Scenario: Playback qualification
- **WHEN** a configuration is advertised for a specific output cadence
- **THEN** the record includes measured real and displayed rates, frame intervals, missed slots, latency, GPU cost, peak storage and visual checks against real-only playback on that configuration
