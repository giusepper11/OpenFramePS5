# Proposal

## Why

The planner can locate a candidate in time but cannot show whether an image
at that instant is useful. The 30 to 60 FPS research target needs a repeatable
way to expose motion errors, HUD damage and unsafe interpolation across cuts.

## What Changes

- Add a host-only C99 laboratory with synthetic 60 Hz reference sequences.
  Supply only even frames to color-only methods and score withheld odd frames.
- Compare previous-frame repetition, equal blending and a bounded global
  motion baseline on the same pairs. Exercise the planner's reset path.
- Emit reproducible per-pair image and region errors, explicit skipped pairs
  and optional images for visual inspection.
- Exercise exact controls and failure cases in the existing test harness.

## Capabilities

### New Capabilities

- `interpolation-evaluation` — deterministic sampling, baseline comparison,
  reset accounting and reporting for synthetic image sequences.

### Modified Capabilities

## Impact

Add private tests and a test executable under `tests/`, top-level CMake test
registration and usage documentation. Reuse the existing Docker mounts and
native CTest entry point. Leave the installed SDK, planner contract, runtime
dependencies and public C API unchanged. GPU work, console measurements and
production interpolation remain separate changes.
