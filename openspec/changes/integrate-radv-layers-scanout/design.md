## Context
Build 11 supplied zero masks, one motion vector per pixel and CPU tiled presentation.

## Goals / Non-Goals
Validate each reusable path on console at 1920×1080 to 3840×2160 with a 59.94 Hz target and no FG intervals above 25 ms. Preserve native references. No physical input latency claims.

## Decisions
Use adapter-owned render targets with explicit layer data. Keep the existing AMD binaries. Use four buffers so the next pair cannot overwrite the currently displayed or pending slot. Timed output bypasses CPU readback. Keep mapped captures separate from timing. Compare treated and untreated FG plus matched build 11 outputs.

## Risks / Trade-offs
External memory requires device support, alignment and synchronized lifetime. Log the selected path and keep a CPU fallback. Transparency remains approximate with two layers. Measure frame tails as well as average cadence.
