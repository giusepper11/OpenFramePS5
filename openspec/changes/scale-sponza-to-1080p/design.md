# Design

## Context

The previous profile used aligned display dimensions and a CPU resize after readback.

## Goals / Non-Goals

Keep the 2× ratio, input conventions and controller mappings. Do not change the fixed portable contract or imply a guaranteed rate.

## Decisions

Use shared dimensions, derive per-pass allocation and dispatch counts from their actual grids, and transfer BGRA to tiled memory at unity scale. Keep a real-only fallback. Verify a full scene and synthetic controls before installation.

## Risks / Trade-offs

Higher allocation size and synchronous transfer costs can reduce cadence. Test partial tiles and mip edges, keep a verified backup, and distinguish host observations from console counters.
