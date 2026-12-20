# Design

## Context
Build 8 applies detail recovery at presentation and rotates the real endpoints after submission. A midpoint can have a similar average gradient to its neighbors while individual pixels fluctuate.

## Goals / Non-Goals
Reduce shadow fluctuations and retain edge detail within 256 MiB of owned effects memory. Keep the public SDK, temporal history and HUD unchanged. Native UHD interpolation and new persistent frame surfaces are outside scope.

## Decisions
Enable SP_COMPACT_GUARD for Hangar RT build 9, profile 16. Use the two existing real endpoints before rotation to limit inconsistent midpoint detail during GPU presentation. Preserve the real presentation path and avoid globally reducing sharpening. Profile 15 is the build 8 baseline and profile 12 provides the earlier stability reference.

## Risks / Trade-offs
Real motion can reveal content absent from either endpoint at a fixed screen coordinate. Check silhouettes for smearing or double edges and inspect floor shadows for flicker. Compare normalized frame changes and endpoint excursions alongside spatial gradients in all four 34-frame regions. Measure GPU overhead and report external VideoOut separately.
