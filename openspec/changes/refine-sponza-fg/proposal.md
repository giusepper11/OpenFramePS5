## Why

Build 10 leaves visible trails at newly exposed surfaces and averages 42.925 ms to the real flip with interpolation. Test a later sampling deadline and improve reconstruction on moving multilayer geometry.

## What Changes

- Render perforated rotating objects with translucent surfaces in the UHD benchmark.
- Refine disocclusion handling and measure matched midpoint errors.
- Reduce sampling delay while preserving the 60 Hz target and confirmed ordering.

## Capabilities

### New Capabilities
- `sponza-layered-motion` covers the layered scene and timing benchmark.

### Modified Capabilities

## Impact

Sponza viewer, experimental shaders, tests and capture tooling. No public C API change.
