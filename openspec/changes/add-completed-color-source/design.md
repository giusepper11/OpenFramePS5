## Context

The FGNG reference consumes previous/current completed color resources in
its supported graphics context. The OpenFrame SDK already requires
renderer cooperation. Its existing planner has no retained resource lifetime.

## Goals / Non-Goals

- Goal: supply a stable pair of distinct completed color frames, independently
  of any interpolation or presentation backend.
- Non-goal: new generator, new GPU backend, native hardware compatibility
  claim, or access to surfaces outside an explicit producer.

## Decisions

- Keep descriptors and leases, not pixels. The renderer establishes readiness
  and visibility in its own backend and identifies the resource layout.
- Use one outstanding pair. A successful finish drops the older lease and
  retains the current one. A failed consumer may discard both.
- Reject pending, invalid and unsupported inputs without altering retained
  history. A discontinuity warms up again.
- Extend the installed C99 header and existing static library. Do not change
  the existing planner or FSR contracts.

## Risks / Trade-offs

- A producer that violates its lease or aliases resources with different
  handles can invalidate history. The portable source cannot inspect that
  behavior; the real producer must enforce ownership and visibility.
- Metadata is not a promise that a native consumer supports the format.
- One in-flight pair deliberately limits concurrency for a simple lifetime
  contract. The renderer retains control of display and GPU retirement.
