## Why

The FGNG kit builds a verified LSFG 4.0 pack in its own directory. An
OpenFrame user preparing more than one profile needs independent build
outputs and a record of the inputs used for each pack.

## What Changes

- Add a local command for building the pinned FGNG-compatible 3840 × 2160
  LSFG 4.0 pack for Flow 25, 33 or 50.
- Verify the kit and pack, isolate temporary assets, and publish the pack
  with a reproducible JSON report to a new output directory.
- Accept a supported local DLL on WSL or prepared kit inputs on x86-64 Linux.

## Capabilities

### New Capabilities

- `lsfg4-builder` for verified local native graph packaging.

### Modified Capabilities

None.

## Impact

Present Lab tooling and integration documentation. The kit is an explicit
external dependency. The builder does not change the C99 library or the
native graph recorder.
