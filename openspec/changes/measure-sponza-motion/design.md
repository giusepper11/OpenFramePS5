# Design

## Context
The prior build defers confirmation of a real flip. Poll completion time alone cannot establish the actual spacing between flips.

## Goals / Non-Goals
Test identical motion with FG off and on, and compare generated frames with native raster at the same simulated time. Exclude wireless and panel latency.

## Decisions
Collect direct 4K outputs before the HUD in a separate pass. For timing, apply a deterministic camera path for 240 real samples per camera, with cuts at the same indices in both passes. Associate each submitted tag with the originating sample and record raw status before another submission. Drain pending work before saving the trace.

## Risks / Trade-offs
Validate clock units, monotonicity and submission bounds before interpreting a status timestamp. Report confirmation bounds separately if the clock cannot be validated. Native raster includes aliasing and differences from FSR. A fixed control and neighboring real frames provide context.
