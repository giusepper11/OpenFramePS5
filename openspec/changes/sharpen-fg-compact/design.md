# Design

## Context
Stable Compact reprojects real history at 1920×1080. Its 2× presentation pass already reads a neighborhood, bounds interpolation and composites the HUD.

## Goals / Non-Goals
Recover fine detail on both frame types within the current allocation and 60 FPS target. Keep temporal accumulation, jitter, motion estimation and UI unchanged. Native UHD interpolation is outside scope.

## Decisions
Enable SP_COMPACT_DETAIL on top of SP_COMPACT_STABLE for Hangar profiles 13 (first trial) 14 (rebalanced trial) and 15 (final calibration). Reuse the presentation neighborhood to scale detail according to local contrast and bound excursions before HUD composition. A separate sharpened surface would increase allocation and bandwidth. Filtering before temporal accumulation could feed sharpening errors into later frames.

## Risks / Trade-offs
A higher gradient may indicate ringing or shimmer. Inspect moving silhouettes, shadows and floor reflections alongside real and midpoint gradients, frame changes and endpoint excursions. Profile 12 is the stability baseline. Profile 10 is a full-path comparison and cannot establish true midpoint accuracy.
