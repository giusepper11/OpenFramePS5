# Design

## Context

Build 3 uses 256×256 base color only, full HD scanout and synchronous presentation. The pinned shader inventory includes RCAS.

## Goals / Non-Goals

Retain real and generated cadence where possible. Compare detail at a single pose without changing the default raster resolution or the public SDK.

## Decisions

Preserve 1024² BC7 mip chains for color, normal and material properties. Bind one geometry set with a variable viewport. Keep 540p source modes independent of the optional 1080p raster and Native AA references. Reserve FG for the main profile. Apply RCAS to reconstructed images before presenting the HUD. Use eight jitter phases at native and 32 at 2×. Reset incompatible histories. Lock only the pose so temporal accumulation continues.

## Risks / Trade-offs

Increased memory and shading cost can miss a refresh. Validate performance on the console with the same tour and 30 Hz target. Keep the prior image for rollback. Do not redistribute local assets.
