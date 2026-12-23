## Why

The portable planner reads borrowed descriptors for one call. A cooperating
renderer needs a dedicated color-only input contract to retain previous and
current completed frames without running a generation algorithm.

## What Changes

- Add a versioned completed-color source with one active pair per view.
- Require producer-confirmed readiness and read-only leases.
- Track format, transfer, layout, IDs, timestamps and extent.
- Break history on discontinuities and prevent early release.
- Validate the portable contract with synthetic producer surfaces.

## Capabilities

### New Capabilities

- `completed-color-source`: Acquire consecutive completed color frames from an
  explicit producer, hold them through consumer retirement and reset safely.

### Modified Capabilities

None.

## Impact

Adds a portable C99 API and tests without changing the frame planner or GPU
generator. Native GPU completion and use in a cooperating PS5 application
remain separate validation tasks. No retail game integration or generation
algorithm is included.
