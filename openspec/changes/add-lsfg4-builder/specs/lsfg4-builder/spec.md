## ADDED Requirements

### Requirement: Verified local LSFG 4.0 pack

The builder SHALL accept a pinned FGNG kit archive and exactly one explicit
local source, either the supported `Lossless.dll` or a prepared kit work
directory. In single-pack mode it SHALL produce a 3840 × 2160 `lsfg4.ngp` whose SHA-256 matches
the reference for Flow 25, 33 or 50. The default SHALL be Flow 33.

#### Scenario: Generate the default profile from prepared inputs

- **WHEN** the user provides the pinned kit and matching prepared inputs
- **THEN** the builder writes the verified Flow 33 pack and a JSON report
  to the new output directory
- **AND** the report records the input mode, resolution, flow, kit hash,
  pack hash and byte size without local paths

#### Scenario: Generate an explicit profile from a supported DLL

- **WHEN** the user selects Flow 25 or 50 and provides the pinned kit and
  supported DLL in WSL with Windows interop
- **THEN** the builder verifies the DLL and builds the selected pack
- **AND** the report includes the verified DLL digest

### Requirement: Flow 33 auto profile

The builder SHALL accept an opt-in `--profile auto` option for Flow 33 SDR.
It SHALL verify the pinned graph template, construct the two smaller size
tiers and verify all three pack digests before publishing.

#### Scenario: Generate all auto profile tiers

- **WHEN** the user selects the auto profile with the pinned kit, a supported
  input and a new output directory
- **THEN** the builder publishes `graph2160.ngp`, `graph1440.ngp` and
  `graph1080.ngp` together
- **AND** the JSON report lists each pack's resolution, name, byte size and digest

#### Scenario: Reject incompatible options or a mismatched tier

- **WHEN** the auto profile is combined with a different flow or experimental HDR,
  or a generated tier fails its digest check
- **THEN** the builder fails and publishes no output directory

### Requirement: Automatic Hangar RT selection

The opt-in auto viewer SHALL keep the 1080p SDR source and display fixed.
It SHALL choose the next internal graph or direct presentation using measured
producer p95 and real presentation delays over 60 pairs at a drained boundary.

#### Scenario: Load exceeds the interpolation budget

- **WHEN** producer p95 reaches 24.5, 26 or 28 ms
- **THEN** the next window uses at most 1440p, 1080p or direct output respectively
- **AND** more than one late real interval forces at least one step down when generating

#### Scenario: Load subsides

- **WHEN** two consecutive windows each have at most one late real interval
  and producer p95 below the next tier's pressure threshold by more than 1.5 ms
- **THEN** the next window upgrades one tier and resets its recovery counter

### Requirement: Continuous comparison

The optional continuous Hangar comparison SHALL keep one producer session
per controller and advance presentation tags across all reporting windows.
It SHALL finish the current pair before changing tiers and keep the last
real image available to resume interpolation after direct presentation.

#### Scenario: Continuous reference

- **WHEN** the reference phase completes a group of 60 source pairs
- **THEN** the viewer applies the original automatic policy without replaying
  the seed or restarting the source

#### Scenario: Rapid pressure and gradual recovery

- **WHEN** three of the last four real pairs reach a pressure threshold
- **THEN** the fast controller selects the deepest qualifying tier for the next pair
- **AND** after the first two pairs per tier, four late intervals in eight
  cause a downgrade when generating
- **AND** upgrading one tier requires 60 consecutive on-time pairs below
  the recovery threshold

### Requirement: Delayed direct recovery

The optional recovery comparison SHALL retain the fast controller's pressure
thresholds and require 90 consecutive stable pairs to leave direct mode.
Upgrades between generated tiers SHALL retain the 60-pair rule.

#### Scenario: Two bursts separated by 60 stable pairs

- **WHEN** a burst forces direct mode and a second burst follows after 60 stable pairs
- **THEN** the recovery controller stays in direct mode between them
- **AND** a producer slot may be primed before its presentation only after its last GPU read completes

### Requirement: Native presenter

The opt-in native presenter SHALL process shared producer frames, generate
midpoints and write scanout buffers without Vulkan calls in the presenter.
The Hangar renderer retains its Vulkan device.

#### Scenario: Check conversions before live presentation

- **WHEN** the presenter attaches the display
- **THEN** it checks sampled conversion results and real passthrough at
  1080p, 1440p and 2160p against a synthetic CPU reference
- **AND** any mismatch prevents the live run

#### Scenario: Batch native conversions and overlap recording

- **WHEN** the native batch mode generates a midpoint
- **THEN** the output conversion follows the graph in the same submission
- **AND** overlapping CPU recording uses separate command storage until
  the input conversion completes before graph submission

#### Scenario: Exercise standalone initialization

- **WHEN** the isolated initialization probe starts
- **THEN** it initializes AGC once, checks synthetic conversions and generates
  a synthetic midpoint in scratch memory without starting the Vulkan renderer
- **AND** it exits without entering the Hangar presentation path

#### Scenario: Repeat pressure without resetting history

- **WHEN** the long native soak plan runs
- **THEN** three consecutive burst cycles share one 2880-pair session
- **AND** each 60-pair reporting window preserves the active tier across boundaries

#### Scenario: Run the standalone graph without a graphics driver archive

- **WHEN** the Lab 60 diagnostic is linked
- **THEN** the executable includes the native recorder and conversion path
  without Vulkan, RADV or display imports
- **AND** the synthetic midpoint test runs without creating a renderer

#### Scenario: Protect real frames during sustained pressure

- **WHEN** Lab 61 observes two consecutive producer durations of at least 30500 microseconds
- **THEN** it selects direct output for the next pair
- **AND** during direct output with a saturated sample the next render can start
  after the current conversion and input retirement, at least 27 ms after the previous real flip
- **AND** a lone high sample does not trigger the early transition

#### Scenario: Compare controllers on repeated bursts

- **WHEN** Lab 62 compares Labs 54, 57, 58 and 61
- **THEN** each controller runs three continuous 960-pair cycles in its own process
- **AND** the report distinguishes per-cycle rates and late intervals from phase percentiles

### Requirement: Isolated build and verified publication

The builder SHALL run the kit in a temporary directory. It SHALL preserve
its inputs and any pre-existing output directory. A failed validation or
build SHALL publish no pack or build report.

#### Scenario: Invalid input or generated pack

- **WHEN** the archive has an unknown digest, the source is incompatible,
  the kit fails, or the generated pack digest differs from the reference
- **THEN** the command fails with an error and publishes no output directory

#### Scenario: Existing output directory

- **WHEN** the requested output directory already exists
- **THEN** the builder rejects the request and preserves its contents

### Requirement: Experimental 4K linear color

The opt-in `--experimental-hdr` profile SHALL set H to one, use RGBA16F
for external color and keep the motion pyramid at its original precision.
The builder SHALL verify independent pack and SPIR-V digests before publication.

#### Scenario: Exercise the three profiles with synthetic light

- **WHEN** Hangar Labs 14 or 15 load the experimental Flow 50, 33 and 25 packs
- **THEN** the Vulkan graph receives synthetic linear samples in [0, 7.5]
  and returns a 1080p SDR preview after interpolation
- **AND** the standalone RGBA8 console client rejects FP16 packs before submission
