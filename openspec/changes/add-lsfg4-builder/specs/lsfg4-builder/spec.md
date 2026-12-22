## ADDED Requirements

### Requirement: Verified local LSFG 4.0 pack

The builder SHALL accept a pinned FGNG kit archive and exactly one explicit
local source, either the supported `Lossless.dll` or a prepared kit work
directory. It SHALL produce a 3840 × 2160 `lsfg4.ngp` whose SHA-256 matches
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
