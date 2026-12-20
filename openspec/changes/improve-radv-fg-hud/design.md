## Context
Build 12 averaged 41.686 ms to the real flip. It recorded 14.4589 MAE on the build 11 exposed mask.

## Goals / Non-Goals
Lower latency and exposed error while holding 59.94 Hz with no intervals above 25 ms. Exclude physical controller and panel delays.

## Decisions
Use bounded feedback from confirmed presentation times. Upload a compact glyph description for GPU composition after interpolation. Compare the output against CPU HUD pixels. Use independent layer motion and coverage to recover background. Freeze the comparison mask across builds and preserve previous files.

## Risks / Trade-offs
Sampling too late can miss refreshes. Maintain a fallback and measure tails. Keep captures separate from timing and check for foreground regressions.
