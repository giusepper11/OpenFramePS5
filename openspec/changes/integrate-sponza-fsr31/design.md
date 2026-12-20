# Design

## Context

The viewer has a synchronous 1080p flip path. The portable planner and fixed synthetic profile have independent consumers.

## Goals / Non-Goals

Use the pinned classic compute passes on live scene inputs and preserve controls. No asynchronous presentation or portable ABI change.

## Decisions

Use 512×288 real frames and 1024×576 effect outputs for aligned optical flow. Keep the same source size across modes. Expand unfiltered color when reconstruction is disabled. Sample jitter only for reconstruction. Use depth and unjittered velocity from camera reprojection. Composite a single HUD after effects and measure confirmed flips. Allow a 30 Hz real-frame target for comparisons.

## Risks / Trade-offs

Readback and serial presentation affect cadence. Distinguish confirmed flips from physical display measurements. Save and verify the previous title before replacement.
